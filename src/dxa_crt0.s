; ===========================================================================
;  dxa_crt0.s -- header and start-up of a DeOSmsx application (.DXA)
;  (docs/API.md). Linked first, with --code-loc 0x8010 and
;  --data-loc 0xB000: code and constants in 8000h-AFFFh, variables in
;  B000h-BFFFh of the application's own segment.
;
;  8000h  "DXA1"
;  8004h  the API version it needs
;  8005h  0
;  8006h  start: clears the variables, copies the initialised ones, calls
;         dxa_init
;  8008h  dxa_event: called for every event (EV, include/deos.h)
;  800Ah  dxa_info: flags and name (dxa_info_t)
; ===========================================================================
        .module dxa_crt0
        .globl  _dxa_init, _dxa_event, _dxa_info, _dxa_free
        .globl  s__DATA, l__DATA, s__INITIALIZER, l__INITIALIZER, s__INITIALIZED

        .area   _HEADER (ABS)
        .org    0x8000
        .ascii  "DXA1"
        .db     13, 0               ; API 13 (sdk/deos.h API_VERSION: keep the same)
        .dw     start
        .dw     _dxa_event
        .dw     _dxa_info

        .area   _HOME
        .area   _CODE
        .area   _INITIALIZER
        .area   _GSINIT
        .area   _GSFINAL
        .area   _CODEEND
        .area   _DATA
        .area   _INITIALIZED
        .area   _BSEG
        .area   _BSS
        .area   _HEAP

        .area   _CODE
start:
        ld      bc, #l__DATA
        ld      a, b
        or      c
        jr      z, 1$
        ld      hl, #s__DATA
        ld      (hl), #0
        dec     bc
        ld      a, b
        or      c
        jr      z, 1$
        ld      d, h
        ld      e, l
        inc     de
        ldir
1$:
        ld      bc, #l__INITIALIZER
        ld      a, b
        or      c
        jr      z, 2$
        ld      de, #s__INITIALIZED
        ld      hl, #s__INITIALIZER
        ldir
2$:
        call    gsinit
        jp      _dxa_init

        .area   _GSINIT
gsinit:
        .area   _GSFINAL
        ret

;  after all the code: dxa_free, the start of the memory the application
;  may use up to AFFFh (include/deos.h)
        .area   _CODEEND
_dxa_free::
