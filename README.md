# F16 Flight Model｜F16 飛行模型

這是 JoeZ（Chang）原創的 F-16 飛行模型遊戲，網頁版，原始碼是
單一 HTML 檔 `F16-Flight-Model.html`。這個 repo 原本放 Falcon
Scramble 研究筆記，現在改放 F16 飛行模型。

An original F-16 flight model game by JoeZ (Chang), web version.
The source is a single HTML file: `F16-Flight-Model.html`.
This repository previously held the Falcon Scramble research
notes; it now holds the F16 Flight Model.

戰機與場景都是虛構的，平面多邊形風格。沒有使用任何 Falcon
遊戲資產、ROM 或原版美術。

Fictional aircraft and scenery, flat-polygon style. No Falcon
game assets, ROMs, or original artwork are included.

## 怎麼玩｜How to play

下載 Release 壓縮檔 `F16-Flight-Model-web.zip` 並解壓縮，把
`F16-Flight-Model.html` 和 `cockpit-overlay.png` 放在同一個
資料夾，再用瀏覽器開啟 HTML 檔。起飛時是機艙模式視野。
所有檔名一律英文。

Download the Release zip `F16-Flight-Model-web.zip` and unzip
it. Keep `F16-Flight-Model.html` and `cockpit-overlay.png` in
the same folder, then open the HTML file in a browser. Takeoff
starts in cockpit view. All file names are in English.

- C：切換機艙／追尾視野。F1：全資訊開關，控制裝置與控制表
  一起展開或收合。
- C: switch cockpit / chase view. F1: full-info toggle,
  expanding or collapsing the control device panel and the
  control table together.
- 鍵盤：方向鍵／WASD 俯仰滾轉，Q/E 偏航，Shift/Ctrl 油門，
  Space 機槍，Enter/F 飛彈，Tab/T 切換目標，R 回跑道，
  B 煞車。
- Keyboard: arrows/WASD pitch and roll, Q/E yaw, Shift/Ctrl
  throttle, Space gun, Enter/F missile, Tab/T switch target,
  R back to runway, B brake.
- Xbox：左搖桿，RT/LT 油門，A 機槍，B 飛彈，LB/RB 切換
  目標，Y 切換視角。
- Xbox: left stick, RT/LT throttle, A gun, B missile, LB/RB
  switch target, Y view.
- 鎖定由玩家控制，不會主動放棄；只有擊毀目標或玩家切換，
  鎖定才會改變。
- Lock is player-controlled and never auto-abandoned; only
  destruction or the player switching target changes it.

## 特別支援 SOL-R1｜Special support: SOL-R1 / Viper

特別支援 SOL-R1（Viper）飛行搖桿與節流閥，照真實操作對應：

This game specially supports the SOL-R1 (Viper) flight stick
and throttle, mapped to the real controls:

- 搖桿 X/Y：滾轉與俯仰。Stick X/Y: roll and pitch.
- Z 軸節流閥：節流閥位置決定目標速度，從怠速到全推，可校準
  怠速與全推兩端。Z-axis throttle lever: throttle position
  sets target speed from idle to full, with idle/full
  calibration.
- 機槍扳機：joy.cpl 24。Gun trigger: joy.cpl 24.
- 飛彈按鈕（握把頂鈕）：joy.cpl 25。Missile button (grip
  top): joy.cpl 25.
- Grip 27：切換／指定目標，鎖定不會主動放棄，只有玩家能換
  目標。Grip 27: switch / designate target; lock is never
  auto-abandoned, only the player changes target.
- 按鈕 3：切換機艙／追尾視角。Button 3: cockpit / chase
  view switch.

## 功能｜Features

機艙 HUD、左側雷達螢幕、中央圓形姿態儀、右側機場跑道地圖、
多邊形建築、地面火炮、三架敵機、飛機影子、追蹤飛彈、機槍，
擊毀目標 +100 分。

Cockpit HUD, left radar MFD, centre round attitude gauge,
right airport runway map, polygon buildings, ground AAA,
three enemy aircraft, aircraft shadow, homing missiles, gun,
and +100 score per kill.

## 原始碼｜Source

`F16-Flight-Model.html` 就是完整遊戲原始碼（HTML/CSS/JS，
自寫 WebGL）。除了 Release 壓縮檔裡的機艙圖
`cockpit-overlay.png`，沒有其他外部資產；機艙圖只放在 Release
壓縮檔內，不放在這個 repo。

`F16-Flight-Model.html` is the whole game source (HTML/CSS/JS,
self-written WebGL). No external assets except the cockpit
overlay PNG `cockpit-overlay.png` supplied in the Release zip;
the overlay is only in the Release zip, not in this repo.

## 致謝｜Thanks

感謝啟發這套方法的復古 recomp 前輩：rusty-bin、m68krecomp、
Arcade Foundry、RetroRecomp，以及 System 21 研究社群。只學
概念，沒有包含任何前輩的程式碼。

Thanks to the retro recompilation predecessors whose work
inspired the method: rusty-bin, m68krecomp, Arcade Foundry,
RetroRecomp, and the System 21 research community. Concepts
only; no predecessor code is included.
