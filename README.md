# F16 Flight Model

Original F-16 flight model game by JoeZ (Chang), written in C as a
single Windows executable. This repository previously held the
Falcon Scramble research notes; it now holds the F16 Flight Model.

Fictional aircraft and scenery, flat-polygon Model 1-2 style.
No Falcon game assets, ROMs, or original artwork are included.
The cockpit overlay image supplied by the author is embedded
inside the Release executable, so the Release is one file with
no external images.

## Play

Download `F16-Flight-Model.exe` from Releases and run it.
Takeoff starts in cockpit view.

- Keyboard: arrows/WASD pitch and roll, Q/E yaw, Shift/Ctrl
  throttle, Space gun, Enter/F missile, Tab/T switch target,
  C view, R back to runway, B brake.
- Lock is player-controlled: it is never auto-abandoned.
  Only destruction or switching target changes it.

## Special support: SOL-R1 / Viper

This game specially supports the SOL-R1 (Viper) flight stick
and throttle, mapped to the real controls:

- Stick X/Y: roll and pitch
- Z-axis throttle lever: throttle position sets target speed
  (idle to full), with idle/full calibration
- Gun trigger: joy.cpl 24
- Missile button (grip top): joy.cpl 25
- Grip 27: switch / designate target (lock is never
  auto-abandoned; only the player changes target)
- Button 3: cockpit / chase view switch

特別支援 SOL-R1（Viper）飛行搖桿與節流閥：搖桿俯仰滾轉、
Z 軸節流閥控制油門、機槍 joy.cpl 24、飛彈 joy.cpl 25、
Grip 27 切換目標、按鈕 3 切換視角。鎖定由玩家控制，
不會主動放棄。

Features: cockpit HUD, left radar MFD, centre round attitude
gauge, right airport runway map, polygon buildings, ground
AAA, three enemy aircraft, homing missiles, gun, +100 score.

## Build

`src/main.c` is the whole game. The cockpit overlay PNG is
embedded at build time as `src/cockpit_png.h` (generated from
the author's overlay image, not stored in this repository).

```
x86_64-w64-mingw32-gcc -O2 -mwindows -o F16-Flight-Model.exe ^
  src/main.c -lm -lwinmm -lole32 -luuid -lgdi32
```

Logic self-test (any C compiler):

```
gcc -DF16_TEST -O2 -o f16test src/main.c -lm && ./f16test
```

## Thanks

Thanks to the retro recompilation predecessors whose work
inspired the method: rusty-bin, m68krecomp, Arcade Foundry,
RetroRecomp, and the System 21 research community. Concepts
only; no predecessor code is included.
