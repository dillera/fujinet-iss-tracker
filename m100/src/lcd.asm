; lcd.asm - Model 100 LCD and ROM glue for the ISS tracker (z88dk, sccz80).
; The LCD is ten 50x32 controllers (top row 0-4, bottom row 5-9); a byte is
; 8 pixels down a column. Written through the ROM's own routines.

    SECTION code_user
    PUBLIC  _lcd_write, _m100_delay, _m100_cls, _m100_cursor
    PUBLIC  _lcd_chip, _lcd_addr, _lcd_ptr, _lcd_len

defc LCDSEL  = 0x753B    ; HL -> 2-byte chip select entry
defc LCDPUT  = 0x74F6    ; write E bytes from HL at LCD address B
defc LCDTBL  = 0x7643
defc ROMDLY  = 0x7657    ; DCR C / JNZ, 14 T-states a turn
defc CLS     = 0x4231
defc CURON   = 0x4249
defc CUROFF  = 0x424E

; Write lcd_len bytes from lcd_ptr to controller lcd_chip at lcd_addr
; (page << 6 | column). Interrupts are held off around it and always turned
; back on: the ROM scans the keyboard from its timer interrupt. (Don't decide
; from RIM bit 3: VirtualT returns it inverted.)
_lcd_write:
    push    bc
    ld      a,(_lcd_chip)
    add     a,a
    ld      e,a
    ld      d,0
    ld      hl,LCDTBL
    add     hl,de
    di
    call    LCDSEL
    ld      a,(_lcd_addr)
    ld      b,a
    ld      a,(_lcd_len)
    ld      e,a
    ld      hl,(_lcd_ptr)
    call    LCDPUT
    ei
    pop     bc
    ret

; void m100_delay(uint8_t ms)
_m100_delay:
    ld      hl,2
    add     hl,sp
    ld      a,(hl)
    or      a
    ret     z
    push    bc
dl1:
    ld      c,171           ; 171 * 14 T = about 1 ms at 2.4576 MHz
    call    ROMDLY
    dec     a
    jp      nz,dl1
    pop     bc
    ret

_m100_cls:
    push    bc
    call    CLS
    pop     bc
    ret

; void m100_cursor(uint8_t on)
_m100_cursor:
    push    bc
    ld      hl,4
    add     hl,sp
    ld      a,(hl)
    or      a
    jp      z,cu1
    call    CURON
    pop     bc
    ret
cu1:
    call    CUROFF
    pop     bc
    ret

    SECTION bss_user
_lcd_chip:  defs 1
_lcd_addr:  defs 1
_lcd_len:   defs 1
_lcd_ptr:   defs 2
