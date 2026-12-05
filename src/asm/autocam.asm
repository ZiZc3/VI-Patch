; GTA VI (PPSA38500 v01.002.001) Auto-drive chase cam 1.1 by patchespatchespatches: watch cinematic mode from behind the car.
; Build: nasm -f bin -o autocam.bin autocam.asm   (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Cinematic mode (hold D-pad Down) cuts between cinematic shots, also while auto-drive (hold O in cinematic mode)
; drives the car. Those shots come from the game's cinematic-mode camera director (class 0xFE7349F3), not from
; camCinematicDirector. While that director is rendering and the player is in a vehicle, this cave shows the gameplay
; director's own frame instead: the follow camera behind the vehicle, moved further back along its view and up, so
; more of the road and the car's surroundings are in view. The game still runs cinematic mode and its auto-drive;
; only the picture changes. On foot (the idle cinematic shots) the game's own shots stay.
;
; Controls (read at any time; the picture changes only in cinematic mode). Settings last until the game closes.
;   R3 + D-pad Up     chase cam on / off. On at game start; off shows the game's own cinematic shots again, for
;                     story scenes inside the car.
;   L3 + D-pad Up     one step (METRES_PER_STEP) further back, up to MAX_STEPS
;   L3 + D-pad Down   one step closer, down to none: the game's own follow distance
; The camera starts DEFAULT_STEPS steps back and rises RAISE_PER_METRE metres for each metre it moves back.
;
; Hook H_AUTOCAM 0xA79B53  lea rdi,[r13+0x740] (7 bytes) in the camera / viewport update 0xA776F0, right after
;   freecam's H_CAM (0xA79B4C) and before "call 0xA77140" copies the stack camFrame at r14 (= rbp-0xE80) to the
;   viewport. Every path to that copy passes through the hook. Both hooks can be on together; while freecam is
;   on, this cave leaves the frame and its own settings alone.
;   Free here: rcx rdx rsi rdi r8-r11 xmm0-15 (the call right after clobbers them, and takes only rdi and rsi).
;
; Game data used:
;   [CINEMODE_DIR] the cinematic-mode director: one of the director pointers the camera system's init clears at
;     0x467A1A0, filled from the director registry 0x36DB560; its vtable is VT_CINEMODE_DIR
;   director +0x258 render state (0 blending in, 1 fully rendering, 2 blending out, 3 not rendering), +0x25E a
;     flag the camera update (0xA7CE6D) treats as "not rendering" when set
;   [GP_DIR] camGameplayDirector: +0x180 its camFrame, FRAME_SIZE bytes (right, forward, up, packed position,
;     then FOV, near clip, depth of field and blur settings; layout from the frame copy at 0xA77140); +0x230 its
;     active camera, a registered pointer (set through 0x879890, as at 0x4B93580)
;   VT_FOLLOW_VEHICLE_CAMERA the vtable of the gameplay follow camera used in vehicles (class 0xCAD3C7C6). Its base
;     class 0x7D5CFABA (vtable 0xA2E9348) has two subclasses: 0xA0BF521D (vtable 0xA2E94A8) on foot and this one.
;     GTA VI renamed these classes, but their vtables keep the alphabetical source-file order of GTA V's
;     camFollowCamera, camFollowPedCamera, camFollowVehicleCamera (between camCinematicTrainTrackCamera and
;     camScriptedCamera).
;   VT_THIRD_PERSON_CAMERA_NEW the vtable of class ThirdPersonCameraNew (0x1F13C983, the joaat of that name), the
;     newer gameplay camera the game can use instead of the follow cameras, on foot and in vehicles alike; its
;     +NEW_CAMERA_TARGET is the entity it follows, whose vtable is one of class CVehicle's in a vehicle (CPed's on
;     foot)
;   GCAM camFrame the game camera (read directly by other systems, as freecam.asm writes it)
;   PAD1_HELD pad 1 held buttons (freecam.asm's pad layout; L3 0x200 as in vipatch.c)
; State: SETTINGS in the bss tail (zero at game start), reserved in caves.map.
; No imports, no calls out of the cave, no data in the cave (execute-only): constants are immediates.
; Keeps every GPR but rcx rsi rdi r8 r9 r10.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B3C0
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define CINEMODE_DIR      0xADB7128
%define VT_CINEMODE_DIR   0x9F1BC00
%define GP_DIR            0xADB8A30
%define VT_FOLLOW_VEHICLE_CAMERA 0xA2E9608
%define VT_THIRD_PERSON_CAMERA_NEW 0xA2DF1D8
%define NEW_CAMERA_TARGET 0x258         ; the entity a ThirdPersonCameraNew follows
%define VT_VEHICLE_FIRST  0xA38D858     ; class CVehicle (0xF820AAA9) has nine vtables, all in this range
%define VT_VEHICLE_LAST   0xA38FDD8
%define GCAM              0xD826970
%define FREECAM_ON        0xE7C7E00     ; freecam.asm S+ST_ON
%define PAD1_HELD         0xE063660     ; freecam.asm PAD0 + 0x30
%define SETTINGS          0xE7C7FC0

%define RET_AUTOCAM       0xA79B5A

%define BUTTON_L3         0x200
%define BUTTON_R3         0x400
%define BUTTON_UP         0x1000
%define BUTTON_DOWN       0x4000
%define BUTTONS_ON_OFF    (BUTTON_R3 | BUTTON_UP)
%define BUTTONS_FURTHER   (BUTTON_L3 | BUTTON_UP)
%define BUTTONS_CLOSER    (BUTTON_L3 | BUTTON_DOWN)

%define METRES_PER_STEP   2.5
%define DEFAULT_STEPS     7             ; 17.5 m beyond the game's own follow distance
%define MAX_STEPS         16            ; 40 m
%define RAISE_PER_METRE   0.2

; SETTINGS layout. Zero is the start state for every field.
%define SET_OFF           0x00          ; u32: 1 = switched off with BUTTONS_ON_OFF
%define SET_HELD_BEFORE   0x04          ; u32: pad 1 held buttons on the previous frame
%define SET_STEPS_CHANGE  0x08          ; s32: steps added to DEFAULT_STEPS with the D-pad

%define DIR_FRAME         0x180
%define FRAME_SIZE        0xB0          ; the director's next field, its active camera, is at +0x230
%define FRAME_FORWARD     0x10
%define FRAME_POSITION    0x30          ; xyz floats (z up) + two int16 tiles in w
%define DIR_ACTIVE_CAMERA 0x230
%define DIR_RENDER_STATE  0x258
%define DIR_NOT_RENDERING 0x25E
%define RENDER_STATE_OFF  3

; Goes to %2 unless every button in %1 is held now (r8d) and they were not all held on the previous frame (r9d),
; so holding a combination acts once.
%macro SKIP_UNLESS_NEWLY_PRESSED 2
        mov     ecx, r8d
        and     ecx, %1
        cmp     ecx, %1
        jne     %2
        mov     ecx, r9d
        and     ecx, %1
        cmp     ecx, %1
        je      %2
%endmacro

autocam:
        cmp     dword [rel RVA(FREECAM_ON)], 0
        jne     .out
        lea     rdi, [rel RVA(SETTINGS)]
        mov     r8d, [rel RVA(PAD1_HELD)]
        mov     r9d, [rdi+SET_HELD_BEFORE]
        mov     [rdi+SET_HELD_BEFORE], r8d

        SKIP_UNLESS_NEWLY_PRESSED BUTTONS_ON_OFF, .further
        xor     dword [rdi+SET_OFF], 1
.further:
        SKIP_UNLESS_NEWLY_PRESSED BUTTONS_FURTHER, .closer
        cmp     dword [rdi+SET_STEPS_CHANGE], MAX_STEPS - DEFAULT_STEPS
        jge     .closer
        inc     dword [rdi+SET_STEPS_CHANGE]
.closer:
        SKIP_UNLESS_NEWLY_PRESSED BUTTONS_CLOSER, .check_cinematic_mode
        cmp     dword [rdi+SET_STEPS_CHANGE], -DEFAULT_STEPS
        jle     .check_cinematic_mode
        dec     dword [rdi+SET_STEPS_CHANGE]

.check_cinematic_mode:
        cmp     dword [rdi+SET_OFF], 0
        jne     .out
        mov     rsi, [rel RVA(CINEMODE_DIR)]
        test    rsi, rsi
        jz      .out
        mov     r8, [rsi]                       ; only trust the fields below on the expected class
        lea     rcx, [rel RVA(VT_CINEMODE_DIR)]
        cmp     r8, rcx
        jne     .out
        cmp     byte [rsi+DIR_NOT_RENDERING], 0
        jne     .out
        cmp     dword [rsi+DIR_RENDER_STATE], RENDER_STATE_OFF
        je      .out
        mov     rsi, [rel RVA(GP_DIR)]
        test    rsi, rsi
        jz      .out
        mov     r8, [rsi+DIR_ACTIVE_CAMERA]     ; only in a vehicle: on foot the idle cinematic shots stay
        test    r8, r8
        jz      .out
        mov     r9, [r8]
        lea     rcx, [rel RVA(VT_FOLLOW_VEHICLE_CAMERA)]
        cmp     r9, rcx
        je      .in_vehicle
        lea     rcx, [rel RVA(VT_THIRD_PERSON_CAMERA_NEW)]
        cmp     r9, rcx
        jne     .out
        mov     r9, [r8+NEW_CAMERA_TARGET]      ; the newer camera serves both: in a vehicle only if it follows one
        test    r9, r9
        jz      .out
        mov     r9, [r9]
        lea     rcx, [rel RVA(VT_VEHICLE_FIRST)]
        cmp     r9, rcx
        jb      .out
        lea     rcx, [rel RVA(VT_VEHICLE_LAST)]
        cmp     r9, rcx
        ja      .out
.in_vehicle:
        ; The whole frame, so the shot's depth of field and blur go too; the packed position is copied raw.
%assign offset 0
%rep FRAME_SIZE / 16
        vmovups xmm0, [rsi+DIR_FRAME+offset]
        vmovups [r14+offset], xmm0
        vmovups [rel RVA(GCAM+offset)], xmm0
%assign offset offset + 16
%endrep

        mov     ecx, [rdi+SET_STEPS_CHANGE]
        add     ecx, DEFAULT_STEPS
        vcvtsi2ss xmm2, xmm2, ecx
        mov     r10d, __float32__(METRES_PER_STEP)
        vmovd   xmm5, r10d
        vmulss  xmm2, xmm2, xmm5                ; metres back
        mov     r10d, __float32__(RAISE_PER_METRE)
        vmovd   xmm5, r10d
        vmulss  xmm4, xmm2, xmm5                ; metres up
        vxorps  xmm5, xmm5, xmm5
        vinsertps xmm4, xmm5, xmm4, 0x20        ; (0, 0, metres up, 0): world up is z
        vbroadcastss xmm2, xmm2
        vmovups xmm0, [r14+FRAME_POSITION]
        vmovups xmm1, [r14+FRAME_FORWARD]
        vmovaps xmm3, xmm0
        vfnmadd231ps xmm3, xmm1, xmm2           ; position - forward * metres back
        vaddps  xmm3, xmm3, xmm4
        vblendps xmm3, xmm3, xmm0, 8            ; the w lane holds the packed tiles: keep it as it was
        vmovups [r14+FRAME_POSITION], xmm3
        vmovups [rel RVA(GCAM+FRAME_POSITION)], xmm3
.out:   lea     rdi, [r13+0x740]                ; the original instruction
        jmp     RVA(RET_AUTOCAM)
