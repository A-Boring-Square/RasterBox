ENTRY(_start)

KERNEL_VMA = 0xFFFFFFFF80000000;

SECTIONS {
    . = KERNEL_VMA;

    .text : {
        *(.text.entry)   /* Places _start from entry.s at exact byte offset 0x0 */
        *(.text*)
    }

    .rodata ALIGN(4096) : {
        *(.rodata*)
    }

    .data ALIGN(4096) : {
        *(.data*)
    }

    .bss ALIGN(4096) : {
        __bss_start = .;
        *(COMMON)
        *(.bss*)
        __bss_end = .;
    }

    /DISCARD/ : {
        *(.comment)
        *(.eh_frame*)
        *(.note*)
    }

    ASSERT((. - KERNEL_VMA) <= 0x03200000, "RasterBox Error: Kernel exceeds 50 MB memory!")
}
