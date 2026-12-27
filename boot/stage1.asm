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
[ORG 0x7C00]

STAGE2_SECTORS equ 16 ; 8 KB (LBA 1..16)
STAGE2_ADDR equ 0x8000

start:
    cli
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [boot_drive], dl ; Save BIOS boot drive number

    ; Verify BIOS INT 13h Extensions (LBA support)
    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc no_lba_err
    cmp bx, 0xAA55
    jne no_lba_err

    ; Load Stage 2 (16 sectors starting at LBA 1 -> 0x0000:0x8000)
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_err

    ; Jump to Stage 2, passing boot drive in DL
    mov dl, [boot_drive]
    jmp 0x0000:STAGE2_ADDR

no_lba_err:
    mov si, msg_lba
    jmp print_halt

disk_err:
    mov si, msg_disk

print_halt:
    lodsb
    test al, al
    jz .halt
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp print_halt
.halt:
    cli
    hlt
    jmp .halt

boot_drive: db 0
msg_lba: db "RasterBox: BIOS LBA unsupported", 0
msg_disk: db "RasterBox: Stage1 read error", 0

align 4
dap:
    db 0x10 ; Packet size (16 bytes)
    db 0x00 ; Reserved
    dw STAGE2_SECTORS ; Sector count (16 sectors = 8 KB)
    dw STAGE2_ADDR ; Destination offset (0x8000)
    dw 0x0000 ; Destination segment (0x0000)
    dq 1 ; Starting LBA (Sector 1)

; Pad up to MBR Partition Table at offset 446 (0x1BE)
times 446 - ($ - $$) db 0

; Partition 1: Bootable dummy/protective entry for x86_64 USB/BIOS compatibility
db 0x80 ; Bootable flag (required by many real BIOSes)
db 0x00, 0x02, 0x00 ; Starting CHS
db 0xDA ; Partition type (Non-FS Data)
db 0xFF, 0xFF, 0xFF ; Ending CHS
dd 1 ; Starting LBA
dd 0x00020000 ; Size in sectors (64 MB)

; Partitions 2, 3, 4 (Empty)
times 48 db 0

; MBR Boot Signature
dw 0xAA55