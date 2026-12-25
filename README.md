# F16 Flight Model / F16飛行模型

Original F-16 flight model game by JoeZ (Chang), web version.
The source is a single HTML file: `F16-Flight-Model.html`.
This repository previously held the Falcon Scramble research
notes; it now holds the F16 Flight Model.

Fictional aircraft and scenery, flat-polygon style.
No Falcon game assets, ROMs, or original artwork are included.

## Play / 遊玩

Download the Release zip `F16-Flight-Model-web.zip` and unzip it. Keep
`F16-Flight-Model.html` and `cockpit-overlay.png` in the same folder,
then open the HTML file in a browser. Takeoff starts in
cockpit view.

下載 Release 壓縮檔 `F16-Flight-Model-web.zip` 並解壓，將 `F16-Flight-Model.html` 與
`cockpit-overlay.png` 放在同一資料夾，用瀏覽器開啟 HTML。
起飛時為機艙模式視野。C 切換追尾視野，F1 全資訊
開關（控制裝置＋控制表全展開）。機艙 overlay 圖只在 Release
壓縮檔內，不放在本 repo。所有檔名一律英文。

- Keyboard: arrows/WASD pitch and roll, Q/E yaw, Shift/Ctrl
  throttle, Space gun, Enter/F missile, Tab/T switch target,
  C view, F1 full info (control device + control table),
  R back to runway, B brake.
- Xbox: left stick, RT/LT throttle, A gun, B missile,
  LB/RB switch target, Y view.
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
AAA, three enemy aircraft, aircraft shadow, homing missiles,
gun, +100 score. When shot down or crashing, the
jet explodes with fire and shake, the pilot ejects under a
parachute (Falcon 3 style), lands, and returns to the runway.

被擊落或撞機時飛機會爆炸起火並震動，飛行員跳傘下降
（Falcon 3 的感覺），安全落地後自動回跑道。

The runway is drawn like a real one: grass both sides, dark
asphalt, continuous edge lines, 8 threshold piano keys, the
36/18 designator numbers, 3-bar touchdown groups, big aiming
points and centreline dashes. Spawn is just before the RWY 36
threshold, heading north. Target labels de-overlap when
markers cluster.

跑道照真實跑道畫：兩側草地、深色瀝青、連續邊線、8 條
入口斑馬線、36/18 編號、3 條一組著陸區標線、大瞄準點
與中央虛線。初始位置在 RWY 36 入口前，機頭朝北。
目標標記接近時標籤自動避讓不重疊。

Boss ladder: at 1000 points (10 kills) the Red Baron
(vintage red biplane), at 3000 the Mirage 2000, at 5000
the F-22. Each takes off from the airport runway, chases
your tail and shoots from behind. The Red Baron and Mirage 2000 are not strong; only the F-22 is strong. Beat a boss for +500
points and **missiles +20 (Red Baron), +30 (Mirage 2000),
+40 (F-22)**; the ladder repeats every
5000 points.

魔王階梯：1000 分紅爵士（擊落 10 架，紅色古老雙翼機）、
3000 分幻象2000、5000 分 F22。都由機場跑道起飛、追到
你尾後射擊。紅爵士與幻象2000不強，只有 F22 強。擊敗魔王 +500 分、**飛彈追加：紅爵士 20 枚、
幻象2000 30 枚、F22 40 枚**；
之後每 5000 分循環再來。

Trilingual UI: Traditional Chinese / English / Japanese.
Click the language button at the top right to cycle
繁中 → EN → 日本語; the choice is remembered, and
`?lang=en` / `?lang=ja` / `?lang=zh` also works.
Invite links carry the host language.

三語介面：繁體中文／English／日本語。右上角語言按鈕
循環切換，選擇會記住，也可用 `?lang=en` 等參數。

三言語UI：繁体字中国語／English／日本語。右上の
言語ボタンで切替、選択は保存されます。

Two-player online (WebRTC): the host clicks 連線 (Connect) then
開房間 (Open room) and shares the invite link; the guest opening
the link auto-joins. Position, attitude, score and hits sync in
real time over a PeerJS data channel; the other player shows as
P2 and can be locked and shot down for +100.

雙人連線（WebRTC）：房主按右上「連線」再按「開房間」，
複製邀請連結傳給朋友，朋友點連結自動加入。位置、姿態、
分數與擊中即時同步，對方標記為 P2，可鎖定射擊，擊落 +100。

## Source / 原始碼

`F16-Flight-Model.html` is the whole game source (HTML/CSS/JS,
self-written WebGL, no external assets except the cockpit
overlay PNG and the PeerJS library used only for two-player signalling `cockpit-overlay.png` supplied in the Release zip).

## Thanks

Thanks to the retro recompilation predecessors whose work
inspired the method: rusty-bin, m68krecomp, Arcade Foundry,
RetroRecomp, and the System 21 research community. Concepts
only; no predecessor code is included.
