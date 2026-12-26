.setcpu "6502"

.macro jeq destination
    bne :+
    jmp destination
:
.endmacro
.macro jne destination
    beq :+
    jmp destination
:
.endmacro

PPUSTATUS = $2002
PPUADDR = $2006
PPUDATA = $2007
OAM = $0200
GROUND = 200
PLAY = 1
COMPLETE = 2

.segment "HEADER"
.byte $4e,$45,$53,$1a,1,1,1,0,0,0,0,0,0,0,0,0

.segment "ABI": zeropage
.exportzp coins, level, health, enemy_kills, kill_pulse, damage_pulse
coins:       .res 1
level:       .res 1
health:      .res 1
enemy_kills: .res 1
kill_pulse:  .res 1
             .res 3
damage_pulse:.res 1

.segment "ZEROPAGE": zeropage
.exportzp player_x, player_y, mode, grounded
player_x: .res 1
player_y: .res 1
mode: .res 1
grounded: .res 1
velocity: .res 1
previous_y: .res 1
joy: .res 1
last_joy: .res 1
pressed: .res 1
paused: .res 1
attack: .res 1
facing: .res 1
invincible: .res 1
heal_taken: .res 1
kill_block: .res 1
stage_offset: .res 1
platform_offset: .res 1
coin_offset: .res 1
scan: .res 1
scratch: .res 1
scratch2: .res 1
scratch3: .res 1
sprite_count: .res 1
sx: .res 1
sy: .res 1
tile: .res 1
palette: .res 1
text_ptr: .res 2
screen_pending: .res 1
layer_offset: .res 1
coin_gone: .res 10
enemy_gone: .res 3

.segment "CODE"
reset:
    sei
    cld
    ldx #$ff
    txs
    inx
    stx $2000
    stx $2001
    stx $4010
    lda #0
    tax
@clear:
    sta $0000,x
    inx
    bne @clear
    lda #1
    sta level
    lda #100
    sta health
    bit PPUSTATUS
    jsr vblank
    jsr vblank
    lda #$0f
    sta $4015
    jsr clear_sprites
    jsr draw_screen
main:
    jsr vblank
    lda #0
    sta $2003
    lda #2
    sta $4014
    lda mode
    cmp #PLAY
    bne @scroll
    jsr hud
@scroll:
    bit PPUSTATUS
    lda #0
    sta $2005
    sta $2005
    lda kill_pulse
    sta kill_block
    lda #0
    sta kill_pulse
    sta damage_pulse
    jsr controls
    lda screen_pending
    beq :+
    lda #0
    sta screen_pending
    jsr draw_screen
    jmp @done
:
    lda mode
    cmp #PLAY
    beq @game
    lda pressed
    and #8
    beq @done
    jsr new_game
    jmp @done
@game:
    lda pressed
    and #8
    beq @update
    lda paused
    eor #1
    sta paused
@update:
    lda paused
    bne @done
    jsr physics
    jsr collect
    jsr enemies
    jsr exit_stage
    jsr sprites
@done:
    jmp main

vblank:
    bit PPUSTATUS
    bpl vblank
    rts

controls:
    lda #1
    sta $4016
    lsr a
    sta $4016
    sta joy
    ldx #8
@read:
    lda $4016
    lsr a
    ror joy
    dex
    bne @read
    lda last_joy
    eor #$ff
    and joy
    sta pressed
    lda joy
    sta last_joy
    rts

new_game:
    lda #0
    sta coins
    sta enemy_kills
    sta paused
    lda #1
    sta mode
    sta level
    lda #100
    sta health
start_stage:
    lda level
    sec
    sbc #1
    sta stage_offset
    tax
    lda coin_index,x
    sta coin_offset
    lda platform_index,x
    sta platform_offset
    ldx #9
    lda #0
@coin:
    sta coin_gone,x
    dex
    bpl @coin
    sta enemy_gone
    sta enemy_gone+1
    sta enemy_gone+2
    sta velocity
    sta attack
    sta invincible
    sta heal_taken
    lda #16
    sta player_x
    lda #GROUND
    sta player_y
    lda #1
    sta facing
    sta grounded
    jsr sprites
    jsr draw_screen
    rts

physics:
    lda invincible
    beq :+
    dec invincible
:
    lda attack
    beq :+
    dec attack
:
    lda pressed
    and #2
    beq :+
    lda #10
    sta attack
    lda #$a0
    jsr tone
:
    lda joy
    and #$80
    beq @left
    lda #1
    sta facing
    lda player_x
    cmp #240
    bcs @jump
    inc player_x
    inc player_x
    jmp @jump
@left:
    lda joy
    and #$40
    beq @jump
    lda #0
    sta facing
    lda player_x
    cmp #10
    bcc @jump
    dec player_x
    dec player_x
@jump:
    lda grounded
    beq @gravity
    lda pressed
    and #1
    beq @gravity
    lda #$f5
    sta velocity
    lda #$6a
    jsr tone
@gravity:
    lda #0
    sta grounded
    lda velocity
    cmp #5
    beq :+
    inc velocity
:
    lda player_y
    sta previous_y
    clc
    adc velocity
    sta player_y
    lda velocity
    bmi @done
    lda player_y
    cmp #GROUND
    bcc @platforms
    lda #GROUND
    jmp @land
@platforms:
    ldx platform_offset
    ldy #3
@next:
    lda player_x
    clc
    adc #6
    cmp platform_x,x
    bcc @skip
    lda player_x
    cmp platform_end,x
    bcs @skip
    lda previous_y
    cmp platform_y,x
    beq :+
    bcs @skip
:
    lda player_y
    cmp platform_y,x
    bcc @skip
    lda platform_y,x
    jmp @land
@skip:
    inx
    dey
    bne @next
@done:
    rts
@land:
    sta player_y
    lda #0
    sta velocity
    lda #1
    sta grounded
    rts

; The target coordinates are in sx/sy. Return horizontal/vertical distances.
distance:
    lda player_x
    sec
    sbc sx
    bcs :+
    eor #$ff
    adc #1
:
    sta scratch
    lda player_y
    sec
    sbc sy
    bcs :+
    eor #$ff
    adc #1
:
    sta scratch2
    rts

collect:
    ldx #0
@coin:
    stx scan
    lda coin_gone,x
    bne @next
    txa
    clc
    adc coin_offset
    tax
    lda coin_x,x
    sta sx
    lda coin_y,x
    sta sy
    jsr distance
    lda scratch
    cmp #9
    bcs @next
    lda scratch2
    cmp #9
    bcs @next
    ldx scan
    lda #1
    sta coin_gone,x
    inc coins
    lda #$45
    jsr tone
@next:
    ldx scan
    inx
    cpx #10
    bne @coin
    lda heal_taken
    bne @done
    lda health
    cmp #100
    beq @done
    ldx stage_offset
    lda heal_x,x
    sta sx
    lda #GROUND
    sta sy
    jsr distance
    lda scratch
    cmp #9
    bcs @done
    lda scratch2
    cmp #9
    bcs @done
    lda #1
    sta heal_taken
    lda #100
    sta health
    lda #$34
    jsr tone
@done:
    rts

enemies:
    ldx #0
@loop:
    stx scan
    lda enemy_gone,x
    jne @next
    lda platform_offset
    clc
    adc scan
    tax
    lda enemy_x,x
    sta sx
    lda #GROUND
    sta sy
    jsr distance
    lda scratch2
    cmp #10
    bcs @next
    lda attack
    beq @contact
    lda kill_block
    ora kill_pulse
    bne @contact
    lda scratch
    cmp #19
    bcs @contact
    lda player_x
    cmp sx
    bcc @check_right
    beq @defeat
    lda facing
    bne @contact
    beq @defeat
@check_right:
    lda facing
    beq @contact
@defeat:
    ldx scan
    lda #1
    sta enemy_gone,x
    sta kill_pulse
    inc enemy_kills
    lda #$70
    jsr tone
    jmp @next
@contact:
    lda scratch
    cmp #8
    bcs @next
    lda invincible
    bne @next
    lda #1
    sta damage_pulse
    lda #65
    sta invincible
    lda health
    sec
    sbc #20
    bcs :+
    lda #0
:
    sta health
    lda #$df
    jsr tone
    lda health
    bne @next
    lda #3
    sta mode
    lda #1
    sta screen_pending
    jsr clear_sprites
    rts
@next:
    ldx scan
    inx
    cpx #3
    jne @loop
    rts

exit_stage:
    lda mode
    cmp #PLAY
    bne @done
    lda player_x
    cmp #231
    bcc @done
    lda player_y
    cmp #192
    bcc @done
    lda level
    cmp #3
    beq @complete
    inc level
    jsr start_stage
@done:
    rts
@complete:
    lda #COMPLETE
    sta mode
    jsr clear_sprites
    jsr draw_screen
    rts

tone:
    sta $4002
    lda #$84
    sta $4000
    lda #0
    sta $4001
    lda #$08
    sta $4003
    rts

clear_sprites:
    lda #$ff
    ldx #0
@loop:
    sta OAM,x
    inx
    bne @loop
    lda #0
    sta sprite_count
    rts

sprite:
    ldy sprite_count
    lda sy
    sec
    sbc #1
    sta OAM,y
    lda tile
    sta OAM+1,y
    lda palette
    sta OAM+2,y
    lda sx
    sta OAM+3,y
    tya
    clc
    adc #4
    sta sprite_count
    rts

sprites:
    jsr clear_sprites
    lda mode
    cmp #PLAY
    jne @done
    lda player_x
    sta sx
    lda player_y
    sta sy
    lda #1
    sta tile
    lda facing
    bne :+
    lda #$40
:
    sta palette
    lda invincible
    and #4
    bne :+
    jsr sprite
:
    lda attack
    beq @coins
    lda player_x
    ldx facing
    beq @swingleft
    clc
    adc #8
    bne @swing
@swingleft:
    sec
    sbc #8
@swing:
    sta sx
    lda #2
    sta tile
    jsr sprite
@coins:
    ldx #0
@en:
    stx scan
    lda enemy_gone,x
    bne @enemy_next
    txa
    clc
    adc platform_offset
    tax
    lda enemy_x,x
    sta sx
    lda #GROUND
    sta sy
    lda #4
    sta tile
    lda #2
    sta palette
    jsr sprite
@enemy_next:
    ldx scan
    inx
    cpx #3
    bne @en
    ldx #0
@coin:
    stx scan
    lda coin_gone,x
    bne @coinnext
    txa
    clc
    adc coin_offset
    tax
    lda coin_x,x
    sta sx
    lda coin_y,x
    sta sy
    lda #3
    sta tile
    lda #1
    sta palette
    jsr sprite
@coinnext:
    ldx scan
    inx
    cpx #10
    bne @coin
    lda heal_taken
    bne @flag
    ldx stage_offset
    lda heal_x,x
    sta sx
    lda #GROUND
    sta sy
    lda #5
    sta tile
    lda #3
    sta palette
    jsr sprite
@flag:
    lda #236
    sta sx
    lda #GROUND-8
    sta sy
    lda #6
    sta tile
    lda #1
    sta palette
    jsr sprite
    jsr parallax
@done:
    rts

; Decorative bands move against the explorer at two rates. They stay above
; the playfield and never move the HUD, collision map, coins or enemies.
parallax:
    lda player_x
    lsr a
    lsr a
    sta layer_offset
    lda #$23
    sta palette
    ldx #0
@far:
    lda far_x,x
    sec
    sbc layer_offset
    sta sx
    lda far_y,x
    sta sy
    lda #$85
    sta tile
    jsr sprite
    lda sx
    clc
    adc #8
    sta sx
    lda #$88
    sta tile
    jsr sprite
    inx
    cpx #6
    bne @far
    lda player_x
    lsr a
    sta layer_offset
    lda #$22
    sta palette
    ldx #0
@near:
    lda near_x,x
    sec
    sbc layer_offset
    sta sx
    lda near_y,x
    sta sy
    lda #$86
    sta tile
    jsr sprite
    lda sx
    clc
    adc #8
    sta sx
    lda #$89
    sta tile
    jsr sprite
    inx
    cpx #6
    bne @near
    rts

draw_screen:
    lda #0
    sta $2000
    sta $2001
    bit PPUSTATUS
    lda #$3f
    sta PPUADDR
    lda #0
    sta PPUADDR
    ldx #0
@palette:
    lda colors,x
    sta PPUDATA
    inx
    cpx #32
    bne @palette
    lda mode
    cmp #PLAY
    bne @background
    lda #$3f
    sta PPUADDR
    lda #0
    sta PPUADDR
    ldx stage_offset
    lda terrain_index,x
    tax
    ldy #12
@terrain:
    lda terrain_hues,x
    sta PPUDATA
    inx
    dey
    bne @terrain
@background:
    lda #$20
    sta PPUADDR
    lda #0
    sta PPUADDR
    ldy #0
@row:
    ldx #0
@column:
    lda #32
    cpy #26
    bcc @sky
    lda #$81
    bne @pixel
@sky:
    cpy #5
    bcc @pixel
    cpy #15
    bcc @stars
    cpx #3
    beq @pillar
    cpx #4
    beq @pillar
    cpy #18
    bcc @stars
    cpx #25
    beq @pillar
    cpx #26
    bne @stars
@pillar:
    lda #$84
    bne @pixel
@stars:
    txa
    eor stars,y
    and #$0f
    bne @blank
    lda #$83
    bne @pixel
@blank:
    lda #32
@pixel:
    sta PPUDATA
    inx
    cpx #32
    bne @column
    iny
    cpy #30
    bne @row
    ldx #0
@attr:
    lda #0
    cpx #48
    bcc @attr_byte
    lda #$55
@attr_byte:
    sta PPUDATA
    inx
    cpx #64
    bne @attr
    lda mode
    beq @title
    cmp #PLAY
    bne @ending
    ldx platform_offset
    ldy #3
@platform:
    lda platform_y,x
    clc
    adc #8
    and #$f8
    sta scratch
    lda platform_x,x
    lsr a
    lsr a
    lsr a
    sta scratch2
    lda scratch
    lsr a
    lsr a
    lsr a
    pha
    lsr a
    lsr a
    lsr a
    ora #$20
    sta PPUADDR
    pla
    asl a
    asl a
    asl a
    asl a
    asl a
    ora scratch2
    sta PPUADDR
    lda platform_end,x
    sec
    sbc platform_x,x
    lsr a
    lsr a
    lsr a
    sta scratch3
@pl_tile:
    lda #$82
    sta PPUDATA
    dec scratch3
    bne @pl_tile
    inx
    dey
    bne @platform
    ldx #8
    jsr screen_text
    lda stage_offset
    asl a
    clc
    adc #10
    tax
    jsr screen_text
    jmp @enable
@title:
    jsr title_art
    ldx #0
    jsr screen_text
    ldx #2
    jsr screen_text
    ldx #4
    jsr screen_text
    ldx #6
    jsr screen_text
    jmp @enable
@ending:
    ldx #16
    cmp #COMPLETE
    beq :+
    ldx #20
:
    jsr screen_text
    ldx #18
    jsr screen_text
@enable:
    jsr vblank
    lda #0
    sta $2005
    sta $2005
    lda #$1e
    sta $2001
    rts

title_art:
    ldx #0
    ldy #0
@row:
    lda title_row_high,y
    sta PPUADDR
    lda title_row_low,y
    sta PPUADDR
    lda #16
    sta scratch
@character:
    lda title_map,x
    sta PPUDATA
    inx
    dec scratch
    bne @character
    iny
    cpy #6
    bne @row
    rts

screen_text:
    lda strings,x
    sta text_ptr
    lda strings+1,x
    sta text_ptr+1
    ldy #0
    lda (text_ptr),y
    sta PPUADDR
    iny
    lda (text_ptr),y
    sta PPUADDR
@next:
    iny
    lda (text_ptr),y
    beq @done
    sta PPUDATA
    bne @next
@done:
    rts

hud:
    lda #$20
    sta PPUADDR
    lda #$47
    sta PPUADDR
    lda coins
    jsr decimal
    lda #$20
    sta PPUADDR
    lda #$50
    sta PPUADDR
    lda level
    ora #'0'
    sta PPUDATA
    lda #$20
    sta PPUADDR
    lda #$56
    sta PPUADDR
    lda health
    cmp #100
    lda #'0'
    adc #0
    sta PPUDATA
    lda health
    cmp #100
    bcc :+
    lda #0
:
    jsr decimal
    lda #$20
    sta PPUADDR
    lda #$62
    sta PPUADDR
    ldx #0
@status:
    lda paused
    beq @blank
    lda pause_text,x
    bne @draw
@blank:
    lda #32
@draw:
    sta PPUDATA
    inx
    cpx #6
    bne @status
    rts

decimal:
    ldx #'0'
@tens:
    cmp #10
    bcc @ones
    sbc #10
    inx
    bne @tens
@ones:
    stx PPUDATA
    ora #'0'
    sta PPUDATA
    rts

irq:
    rti

.segment "RODATA"
coin_index: .byte 0,10,20
platform_index: .byte 0,3,6
platform_x:   .byte 64,136,184, 40,112,176, 56,120,184
platform_end: .byte 104,168,224, 80,152,216, 88,168,224
platform_y:   .byte 176,160,176, 168,152,176, 176,152,168
coin_x: .byte 32,52,74,96,116,136,160,184,88,151
        .byte 32,50,70,90,112,134,156,192,62,129
        .byte 32,52,76,98,120,146,172,194,75,143
coin_y: .byte 195,201,196,203,198,195,200,194,170,154
        .byte 201,195,203,198,194,201,196,203,162,146
        .byte 196,201,195,198,203,195,201,196,170,146
enemy_x: .byte 83,145,205, 70,125,208, 92,151,211
heal_x: .byte 216,183,64
colors: .byte $0f,$27,$04,$38, $0f,$03,$13,$24, $0f,$03,$13,$23, $0f,$07,$17,$27
        .byte $0f,$21,$30,$27, $0f,$17,$28,$38, $0f,$15,$25,$35, $0f,$09,$29,$39
terrain_index: .byte 0,12,24
terrain_hues:
    .byte $0a,$1a,$19,$30, $0a,$07,$17,$27, $0a,$19,$29,$39
    .byte $03,$04,$13,$30, $03,$04,$14,$24, $03,$01,$11,$31
    .byte $07,$06,$16,$38, $07,$08,$18,$28, $07,$16,$27,$37
far_x: .byte 14,58,101,145,189,232
far_y: .byte 70,86,68,83,70,84
near_x: .byte 28,66,105,151,195,237
near_y: .byte 115,130,106,120,107,131
title_row_high: .byte $21,$21,$21,$21,$21,$21
title_row_low: .byte $08,$28,$48,$68,$88,$a8
title_map: .incbin "title.nam"
pause_text: .byte "PAUSED"
stars: .byte 8,1,9,2,12,3,6,13,2,11,4,15,3,8,5,13,9,3,15,6,2,9,14,0,7,5,8,2,1,3
strings: .addr title,subtitle,controls_text,prompt,hud_text,stage1,stage2,stage3,won,restart,lost
title: .byte $20,$ad,"R36SX",0
subtitle: .byte $22,$07,"LIGHTS IN THE RUINS",0
controls_text: .byte $22,$84,"PAD WALK  A JUMP  B SWING",0
prompt: .byte $22,$e8,"START TO EXPLORE",0
hud_text: .byte $20,$42,"COIN 00   LV  1  HP 100",0
stage1: .byte $20,$c4,"1  LANTERN GROVE",0
stage2: .byte $20,$c4,"2  GLASS CATACOMBS",0
stage3: .byte $20,$c4,"3  MOONLIT KEEP",0
won: .byte $21,$26,"TRAIL COMPLETE",0
restart: .byte $21,$86,"START TO PLAY AGAIN",0
lost: .byte $21,$29,"TRAIL LOST",0

.segment "VECTORS"
.addr irq,reset,irq

.segment "CHR"
.incbin "tiles.chr"
