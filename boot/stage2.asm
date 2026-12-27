; Copyright (c) 2026 A-Boring-Square
;
; Permission is hereby granted, free of charge, to any person obtaining a copy
; of this software and associated documentation files (the "Software"), to deal
; in the Software without restriction, including without limitation the rights
; to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
; copies of the Software, and to permit persons to whom the Software is
; furnished to do so, subject to the following conditions:
;
; The above copyright notice and this permission notice shall be included in all
; copies or substantial portions of the Software.
;
; THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
; IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
; FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
; AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
; LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
; OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
; SOFTWARE.

[BITS 16]
[ORG 0x8000]

%ifndef KERNEL_SECTORS
%define KERNEL_SECTORS 2048
%endif

KERNEL_START_LBA equ 17
KERNEL_PHYS_BASE equ 0x02000000 ; 32 MB physical
KERNEL_VIRT_BASE equ 0xFFFFFFFF80000000
KERNEL_SIZE equ 0x03200000 ; 50 MB (25 x 2 MB pages)

KERNEL_MMIO_VIRT equ 0xFFFFFFFF83200000 ; phys 0x00000000..0x001FFFFF (VGA at +0xA0000)
BOOT_INFO_PHYS equ 0x003F0000
BOOT_INFO_VIRT equ 0xFFFFFFFF835F0000

; dedicated higher half kernel heap (after 2 MB guard gap at 0xFFFFFFFF83600000)
KHEAP_VIRT_BASE equ 0xFFFFFFFF83800000
KHEAP_PHYS_BASE equ 0x06200000 ; 98 MB physical
KHEAP_SIZE equ 0x02000000 ; 32 MB (16 x 2 MB pages)

; game slot (code, data, bss, and stack)
GAME_PHYS_BASE equ 0x00400000 ; 4 MB physical
GAME_SIZE equ 0x01400000 ; 20 MB (10 x 2 MB pages)

; dedicated lower half game heap (after 2 MB guard gap at 0x01800000)
GAME_HEAP_VIRT_BASE equ 0x01A00000 ; 26 MB virtual
GAME_HEAP_PHYS_BASE equ 0x05200000 ; 82 MB physical
GAME_HEAP_SIZE equ 0x01000000 ; 16 MB (8 x 2 MB pages)

TOTAL_RAM_REQUIRED equ 0x08200000 ; 130 MB physical ceiling

PML4_BASE equ 0x10000 ; 64 KB physical
BOUNCE_SEG equ 0x2000 ; 0x20000 physical (32 KB buffer)
BOUNCE_PHYS equ 0x00020000

stage2_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [boot_drive], dl

    ; enable A20 gate
    call enable_a20
    jc err_a20

    ; verify E820 memory map has >= 130 MB usable RAM
    call verify_ram
    jc err_ram

    ; load flat kernel.bin from Disk -> 0x20000 -> 0x02000000 (32 MB)
    mov dword [current_lba], KERNEL_START_LBA
    mov dword [sectors_left], KERNEL_SECTORS
    mov edi, KERNEL_PHYS_BASE

.load_loop:
    mov eax, [sectors_left]
    test eax, eax
    jz .load_done

    cmp eax, 64
    jbe .read_chunk
    mov eax, 64

.read_chunk:
    mov [dap_count], ax
    mov ebx, [current_lba]
    mov [dap_lba], ebx
    mov dword [dap_lba+4], 0

    xor ax, ax
    mov ds, ax
    mov si, kernel_dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc err_disk

    movzx ecx, word [dap_count]
    shl ecx, 7 ; sectors * 512 / 4 = dwords
    mov esi, BOUNCE_PHYS
    call unreal_memcpy32 ; advances EDI automatically

    movzx eax, word [dap_count]
    add [current_lba], eax
    sub [sectors_left], eax
    jmp .load_loop

.load_done:
    ; set standard VGA mode 13h (reprogrammed to 320x240 mode X in kernel)
    mov ax, 0x0013
    int 0x10

    ; enter 32 bit protected Mode
    cli
    lgdt [gdt32_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp dword 0x08:pm32_entry

enable_a20:
    call check_a20
    jnc .ok
    mov ax, 0x2401
    int 0x15
    call check_a20
    jnc .ok
    in al, 0x92
    test al, 2
    jnz .check
    or al, 2
    and al, 0xFE
    out 0x92, al
.check:
    call check_a20
    jnc .ok
    stc
    ret
.ok:
    clc
    ret

check_a20:
    push ds
    push es
    xor ax, ax
    mov ds, ax
    not ax
    mov es, ax
    mov al, [ds:0x0500]
    mov ah, [es:0x0510]
    mov byte [ds:0x0500], 0x00
    mov byte [es:0x0510], 0xFF
    cmp byte [ds:0x0500], 0xFF
    mov [ds:0x0500], al
    mov [es:0x0510], ah
    pop es
    pop ds
    je .disabled
    clc
    ret
.disabled:
    stc
    ret

verify_ram:
    xor ebx, ebx
    mov di, 0x9000
.next_entry:
    mov eax, 0xE820
    mov ecx, 24
    mov edx, 0x534D4150
    int 0x15
    jc .fail
    cmp eax, 0x534D4150
    jne .fail
    cmp dword [di+16], 1
    jne .cont
    cmp dword [di+4], 0
    jne .cont
    cmp dword [di+0], GAME_PHYS_BASE
    ja .cont
    mov eax, [di+0]
    mov edx, [di+4]
    add eax, [di+8]
    adc edx, [di+12]
    test edx, edx
    jnz .ok
    cmp eax, TOTAL_RAM_REQUIRED
    jae .ok
.cont:
    test ebx, ebx
    jnz .next_entry
.fail:
    stc
    ret
.ok:
    clc
    ret

unreal_memcpy32:
    cli
    push ds
    push es
    lgdt [gdt32_desc]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    jmp $+2
    mov bx, 0x10 ; 32 bit flat data selector
    mov ds, bx
    mov es, bx
    and al, 0xFE
    mov cr0, eax
    xor bx, bx
    mov ds, bx
    mov es, bx
    a32 rep movsd
    pop es
    pop ds
    sti
    ret

err_a20:
    mov si, msg_a20
    jmp halt_msg
err_ram:
    mov si, msg_ram
    jmp halt_msg
err_disk:
    mov si, msg_disk

halt_msg:
    lodsb
    test al, al
    jz .halt
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp halt_msg
.halt:
    cli
    hlt
    jmp .halt


[BITS 32]
pm32_entry:
    mov ax, 0x10 ; 32 bit flat data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x7C00

    ; write RasterBootInfo at 0x003F0000
    mov edi, BOOT_INFO_PHYS
    xor eax, eax
    mov ecx, 16
    rep stosd

    mov edi, BOOT_INFO_PHYS
    mov dword [edi+0], 0x832A0000 ; vga_addr low  (0xFFFFFFFF832A0000)
    mov dword [edi+4], 0xFFFFFFFF ; vga_addr high
    mov dword [edi+8], 320 ; width
    mov dword [edi+12], 240 ; height (Mode X 320x240)
    mov dword [edi+16], 320 ; pitch
    mov dword [edi+20], 8 ; bpp
    mov dword [edi+24], GAME_PHYS_BASE ; 0x00400000
    mov dword [edi+32], GAME_SIZE ; 20 MB
    mov dword [edi+40], KERNEL_PHYS_BASE
    mov dword [edi+48], KERNEL_SIZE ; 50 MB
    movzx eax, byte [boot_drive]
    mov dword [edi+56], eax ; boot_drive
    mov dword [edi+60], KERNEL_SECTORS ; kernel_sectors (exact sector count on disk)

    ; zero 5 page table pages (20 KB) at 0x10000
    mov edi, PML4_BASE
    xor eax, eax
    mov ecx, (5*4096)/4
    rep stosd

    ; PML4[0] -> PDPT_LOW (0x11000) | user (0x07) so ring 3 can traverse lower half
    ; PML4[511] -> PDPT_HIGH (0x12000) | supervisor (0x03)
    mov dword [PML4_BASE+(0*8)],   0x11007
    mov dword [PML4_BASE+(511*8)], 0x12003

    ; PDPT_LOW[0] -> PD_LOW (0x13000) | user (0x07)
    mov dword [0x11000+(0*8)], 0x13007

    ; PD_LOW[0]: temporary 0x000000..0x1FFFFF identity map for trampoline jump
    ; (cleared in .higher_half)
    mov dword [0x13000 + (0*8)], 0x00000083

    ; PD_LOW[1]: unmapped 2 MB guard (0x00200000..0x003FFFFF)

    ; PD_LOW[2..11]: 20 MB game slot (0x00400000..0x017FFFFF -> 10 x 2 MB user: 0x87)
    mov edi, 0x13000 + (2*8)
    mov eax, GAME_PHYS_BASE | 0x87
    mov ecx, 10
.map_game:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .map_game

    ; PD_LOW[12]: unmapped 2 MB guard gap (0x01800000..0x019FFFFF)

    ; PD_LOW[13..20]: 16 MB game heap (0x01A00000..0x029FFFFF -> 8 x 2 MB user: 0x87)
    mov edi, 0x13000+(13*8)
    mov eax, GAME_HEAP_PHYS_BASE | 0x87
    mov ecx, 8
.map_game_heap:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .map_game_heap

    ; PDPT_HIGH[510] -> PD_HIGH (0x14000) (0xFFFFFFFF80000000, supervisor: 0x03)
    mov dword [0x12000+(510*8)], 0x14003

    ; PD_HIGH[0..24]: 50 MB higher half Kernel phys 0x02000000..0x051FFFFF
    ;(supervisor: 0x83)
    mov edi, 0x14000
    mov eax, KERNEL_PHYS_BASE | 0x83
    mov ecx, 25
.map_kernel:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .map_kernel

    ; PD_HIGH[25] (0xFFFFFFFF83200000): phys 0x00000000..0x001FFFFF
    ; (VGA at +0xA0000, supervisor: 0x83)
    mov dword [0x14000+(25*8)], 0x00000083

    ; PD_HIGH[26] (0xFFFFFFFF83400000): phys 0x00200000..0x003FFFFF
    ; (BootInfo at +0x1F0000, supervisor: 0x83)
    mov dword [0x14000+(26*8)], 0x00200083

    ; PD_HIGH[27] (0xFFFFFFFF83600000): unmapped 2 MB guard gap

    ; PD_HIGH[28..43]: 32 MB higher half kernel heap
    ; (0xFFFFFFFF83800000..0xFFFFFFFF857FFFFF, supervisor: 0x83)
    mov edi, 0x14000+(28*8)
    mov eax, KHEAP_PHYS_BASE | 0x83
    mov ecx, 16
.map_kernel_heap:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .map_kernel_heap

    ; enable PAE, long mode, and paging
    mov eax, cr4
    or eax, (1<<5) ; CR4.PAE = 1
    mov cr4, eax

    mov eax, PML4_BASE
    mov cr3, eax

    mov ecx, 0xC0000080 ; IA32_EFER MSR
    rdmsr
    or eax, (1<<8) ; EFER.LME = 1
    wrmsr

    mov eax, cr0
    or eax, (1<<31) ; CR0.PG = 1
    mov cr0, eax

    lgdt [gdt64_desc]
    jmp 0x08:long_mode_entry

[BITS 64]
long_mode_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; jump to the higher half alias of .higher_half (0xFFFFFFFF832083xx)
    mov rax, KERNEL_MMIO_VIRT+.higher_half
    jmp rax

.higher_half:
    ; now executing in higher half so it is now safe to unmap low 0x000000..0x1FFFFF
    mov qword [0xFFFFFFFF83213000], 0
    mov rax, cr3
    mov cr3, rax ; flush TLB

    mov rsp, KERNEL_VIRT_BASE+KERNEL_SIZE-6
    mov rdi, BOOT_INFO_VIRT ; RDI = 0xFFFFFFFF835F0000
    mov rax, KERNEL_VIRT_BASE
    jmp rax

boot_drive: db 0
current_lba: dd 0
sectors_left: dd 0

msg_a20: db "RasterBox: A20 enable failed", 0
msg_ram: db "RasterBox: Need >= 130MB RAM", 0
msg_disk: db "RasterBox: Kernel disk read error", 0

align 4
kernel_dap:
    db 0x10
    db 0x00
dap_count:
    dw 0
    dw 0x0000
    dw BOUNCE_SEG
dap_lba:
    dq 0

align 8
gdt32:
    dq 0x0000000000000000 ; 0x00: null
    dq 0x00CF9A000000FFFF ; 0x08: 32 bit code
    dq 0x00CF92000000FFFF ; 0x10: 32 bit data
gdt32_desc:
    dw $-gdt32-1
    dd gdt32

align 8
gdt64:
    dq 0x0000000000000000 ; 0x00: null
    dq 0x00AF9A000000FFFF ; 0x08: 64 bit code
    dq 0x00CF92000000FFFF ; 0x10: 64 bit data
gdt64_desc:
    dw $-gdt64-1
    dd gdt64

times 8192-($-$$) db 0
