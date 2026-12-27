# F16+F18 Flight Model / F16+F18 飛行模型

Original F-16 / F/A-18 / MiG-29 flight model game by JoeZ (Chang), web version.
Play online: https://yaowen0916.github.io/Falcon-Scramble/

The source is a single HTML file: `Falcon-Scramble.html`
(cockpit artwork in external `cockpit-f16.svg` / `cockpit-f18.svg` /
`cockpit-mig29.svg` beside it; `docs/index.html` is the same file for
GitHub Pages, with the same artwork files beside it in `docs/`). Fictional aircraft and scenery, flat-polygon style.
No Falcon game assets, ROMs, or original artwork are included.

JoeZ（Chang）原創 F-16／F/A-18／MiG-29 飛行模型網頁遊戲。
線上遊玩：https://yaowen0916.github.io/Falcon-Scramble/

原始碼是單一 HTML 檔 `Falcon-Scramble.html`（座艙圖為外連檔
`cockpit-f16.svg`／`cockpit-f18.svg`／`cockpit-mig29.svg` 放在旁邊，
`docs/index.html` 為同一檔供 GitHub Pages，座艙圖同樣放在 `docs/` 旁邊）。虛構飛機與場景，
平面多邊形風格。未包含 Falcon 遊戲資產、ROM 或原版美術。

## Aircraft / 選機

- **1: F-16 Falcon** — flat airfield runway takeoff.
- **2: F/A-18 Hornet** — sea carrier catapult takeoff; trap back
- **3: MiG-29 Fulcrum** — peninsula airfield takeoff (base layout west to east: sea carrier F/A-18 - land airfield F-16 - mountain range - artificial-peninsula MiG-29 east of the mountains, inspired by Japan's Kansai airport: the whole island is the airport, the runway fills it, sea on both sides); left radar, right weapons, centre attitude, metric HUD (km/h, m).
  aboard (arrestor wire) for +200, ditching in the sea is a crash.
- Selection is only before takeoff; once rolling, the panel hides
  and 1/2 no longer switch. Ground set, takeoff, landing and crash
  rules follow the selection, switched in one step.
- Each cockpit has its own HUD and screens. The Hornet HUD follows
  the real Hornet shape (speed/altitude boxes, pitch ladder,
  velocity-vector reticle inside the HUD glass); left DDI radar,
  centre MPCD full-screen map, right DDI weapons page. The carrier
  sits far out at sea with escort ships around it, and F-14 Tomcats
  parked on deck (parked only, not selectable). The jet you did not
  pick is parked too: pick the Falcon and the Hornet sits on the
  carrier; pick the Hornet and the Falcon sits at the airfield.
  When a boss appears and takes off from the runway, the parked
  Falcon visibly taxis into the hangar to clear the airfield.
  Buildings are solid: hitting one at speed explodes (slow taxi
  bumps just stop). The city has a slim Taipei-101-shaped tower.

- **1：F-16 Falcon** 平地機場跑道起飛。
- **2：F/A-18 Hornet** 海上航母彈射起飛；降落攔截索勾住 +200，
- **3：MiG-29 Fulcrum** — 半島機場起飛（基地布局由西到東：海上航母 F/A-18—陸地機場 F-16—山脈分隔—人工半島 MiG-29 在山脈東側，靈感來自日本關西機場，整個島以機場為主、跑道用滿半島、兩側是海）；左雷達、右武器、中央水平儀，HUD 公里／公尺。
  墜海算墜毀。
- 只能起飛前選機，開始滑跑後面板隱藏、按 1／2 不能換。地面、
  起飛、降落、墜毀判定跟著選機一步切換。
- 兩架座艙各自 HUD 與螢幕。Hornet HUD 照真 Hornet 形狀（速度／
  高度小框、俯仰梯、速度向量準心在 HUD 玻璃內）；左 DDI 雷達、
  中 MPCD 整屏地圖、右 DDI 武器頁。航母在遠海，護衛艦散布周圍，甲板停放 F-14（只停放，不選機）。沒選的那架也停放：選 Falcon 時 Hornet 停在航母上，選 Hornet 時 Falcon 停在機場停機坪。魔王出現由跑道起飛時，停放的 Falcon 會滑進停機棚讓出機場。建築物是實心的：高速撞上爆炸，慢速輕碰只停住。市區有修長的 101 形狀高樓。

## Controls / 操作

- Keyboard: arrows/WASD pitch and roll, Q/E yaw, Shift/Ctrl
  throttle, Space gun, Enter/F missile, Tab/T switch target,
  C view, F1 full info, R back to runway/deck, B brake, P pause.
- Xbox: left stick, RT/LT throttle, A gun, B missile,
  LB/RB switch target, Y view.
- Lock is player-controlled: never auto-abandoned; only
  destruction or switching target changes it.

鍵盤：方向鍵／WASD 俯仰滾轉、Q/E 偏航、Shift/Ctrl 油門、
Space 機槍、Enter/F 飛彈、Tab/T 切換目標、C 視角、F1 全資訊、
R 回跑道／甲板、B 煞車、P 暫停。Xbox：左搖桿、RT/LT 油門、
A 機槍、B 飛彈、LB/RB 切換目標、Y 視角。鎖定由玩家控制，
不會主動放棄。

## Special support: SOL-R1 / Viper

Specially supports the SOL-R1 (Viper) flight stick and throttle:
stick roll/pitch, Z-axis throttle lever sets target speed with
idle/full calibration, gun trigger joy.cpl 24, missile joy.cpl 25,
Grip 27 switch/designate target, button 3 cockpit/chase view.

特別支援 SOL-R1（Viper）：搖桿俯仰滾轉、Z 軸節流閥控制油門、
機槍 joy.cpl 24、飛彈 joy.cpl 25、Grip 27 切換目標、按鈕 3
切換視角。

## Features / 特色

Cockpit HUD, radar, attitude gauge, runway/carrier map, polygon
buildings, ground AAA, enemy aircraft, aircraft shadow, homing
missiles, gun, +100 score. Shot down or crashing: explosion,
fire, shake, pilot ejects under a cone parachute (Falcon 3 style),
lands, and returns to the runway/deck.

Bosses in era order: Red Baron (1916), A6M Zero (1939), P-51 (1940),
N1K2-J Shiden Kai (1943), F-104 (1954), F-15 (1972), Su-27 (1977),
Mirage 2000 (1978), F-22 (1997). When your missiles run out the next
boss appears; naval types launch from the carrier, US Air Force types
from the base runway, the rest from the peninsula airfield. WWII bosses
are weakest, 4th-generation jets stronger, the F-22 chase strongest.
Missile loadout: F-16 6, F/A-18 8, MiG-29 6; when missiles run out the next boss appears. Beat a boss for +500 and missiles refilled to your aircraft's loadout. After the final boss
you are low on fuel: land on a runway or the carrier deck and stop for
MISSION SUCCESS (+1000), then the era cycle repeats.

機艙 HUD、雷達、水平儀、跑道／航母地圖、多邊形建築、地面
防空砲、敵機、飛機影子、追蹤飛彈、機槍、擊落 +100。被擊落
或撞機：爆炸起火震動，飛行員錐狀傘跳傘（Falcon 3 的感覺），
落地回跑道／甲板。

魔王年代順序：紅爵士（1916）→零式艦上戰鬥機（1939）→P-51（1940）→
紫電改（1943）→F-104（1954）→F-15（1972）→Su-27（1977）→
幻象2000（1978）→F-22（1997）。飛彈用盡時下一位魔王出現；海軍款
由航母起飛、美系空軍款由基地跑道起飛、其他由半島機場起飛。
二戰魔王最弱、四代稍強、F-22 追擊最強。飛彈掛載 F-16 6 枚、F/A-18 8 枚、MiG-29 6 枚，飛彈用盡魔王出現；擊敗 +500，飛彈補滿各自掛載。
打完最後魔王後油料不足，降落跑道或航母甲板停穩顯示「任務成功」
+1000，之後年代循環再來。

Trilingual UI: Traditional Chinese / English / Japanese, top-right
button cycles 繁中 → EN → 日本語, choice remembered, `?lang=` works.

三語介面：繁體中文／English／日本語，右上角循環切換，選擇
記住，`?lang=` 參數可用。

Two-player online (WebRTC): host clicks 連線 (Connect) then
開房間 (Open room) and shares the invite link; guest auto-joins.
Position, attitude, score and hits sync in real time (PeerJS);
the other player shows as P2 and can be locked and shot for +100.

雙人連線（WebRTC）：房主按「連線」再按「開房間」，複製邀請
連結傳給朋友，朋友點連結自動加入。位置、姿態、分數、擊中
即時同步，對方標記 P2，可鎖定射擊，擊落 +100。

Airport-city highway: an elevated four-lane dual carriageway with
traffic runs from the interchange east of the F-16 airfield, across
the river, to the city-south interchange by the 101 tower, then
east through the mountain tunnel (Hsuehshan-style bore under the
ridge), out the other side on a viaduct over the land north of
the peninsula (the bay there is filled land joining the
mountain foothills to the peninsula north end), to the office centre at the north end of the artificial
peninsula, where the road ends (few roads on the island, the runway fills it) (HWY on the map, tunnel dashed TUN). Eight target aircraft are concentrated four over the
land and four over the peninsula, with none around the carrier
(F/A-18 stays Easy); AAA is three turrets in each of four zones: land base (F-16 faction), carrier escorts (F/A-18 faction) and artificial peninsula (MiG-29 faction) fire only on visiting aircraft and cannot be locked or shot down by their own side; the three city turrets belong to no faction, fire on every aircraft, and anyone may shoot them down. Auto-land (digit key 0 or the on-screen button; press 0 again
to cancel): tired, or after beating the boss, the PC flies you
home to your own base, lands and stops; in the low-fuel finale
an arrow points home and auto-landing completes the mission. Three attack
helicopters sit parked on the west helipads, rotors turning at
ground idle.

機場到市區高速公路：高架雙向四車道有車流，從 F-16 機場東側
交流道跨河連到 101 市區南側交流道，再往東穿入山脈雪隧，
另一邊出來跨半島北邊陸地高架接到半島（北邊海灣已填成陸地，連接山麓與半島北端），到人工半島北端的辦公中心就停（島上公路不多，跑道用滿整個半島）（地圖標示 HWY，隧道段白色虛線 TUN）。MiG-29
靶機共八架，集中陸地上空四架、半島上空四架，航母周邊沒有，
F/A-18 保持 Easy；防空砲四區各三座：陸地基地（F-16 陣營）、航母護衛艦（F/A-18 陣營）、人工半島（MiG-29 陣營）只打外來飛機，自己陣營不打也不能被自己鎖定打掉；市區三座不屬於任何陣營，打所有飛機，任何飛機都可以打掉它。自動降落
（數字鍵 0 或畫面按鈕，再按 0 解除）：玩累或打敗魔王後由
PC 控制飛回自己的基地降落停穩；油料不足時箭頭指向所屬
基地，自動降落一樣達成任務。
半島機場西側停機坪停放三架戰鬥直升機，旋翼慢轉。人工半島外圍有軍事防禦建築：海堤迷彩裝甲帶、八座碉堡（射擊孔朝海、斜紋裝甲線）、三座防空砲工事平台與南端兩座海岸砲塔。

The MiG-29 HUD pillar slits are filled with dark fuselage colour,
and the MiG-29 HUD symbology is scaled and centred inside the
measured HUD glass between the pillar inner edges.

MiG-29 HUD 柱子中間的透明白線已補機身暗色，HUD 綠字縮放並
置中在柱子內緣之間的玻璃內，準心在玻璃中心。

The metal glareshield below the MiG-29 HUD is opaque: the
transparent slit between its top arc and the black shield body
is filled with dark metal colour.

MiG-29 HUD 下方金屬儀表罩不透光：上緣弧線與黑色罩體之間的
透明縫已填暗金屬色。

The MiG-29 HUD symbology sits about three character heights
lower inside the glass, reticle centre lowered with it.

MiG-29 HUD 綠字在玻璃內再往下移約三字高，準心中心同步下移。

Boss models rebuilt to their real planforms: A6M Zero (elliptical
wing, long framed greenhouse canopy, hinomaru, 3-blade prop), P-51
Mustang (bubble canopy, dorsal fillet, invasion stripes, belly
radiator scoop, 4-blade prop) and Su-27 Flanker (long drooped nose,
LERX, widely spaced twin engines with tail sting, tall twin fins,
blue camo, red stars).

魔王模型依真機平面圖重做：零式橢圓翼、長框溫室座艙、日之丸、
三葉螺旋槳；P-51 泡艙、背鰭、入侵條紋、腹下散熱器、四葉
螺旋槳；Su-27 長下垂機鼻、邊條翼、寬距雙發尾刺、高雙垂尾、
藍迷彩紅星。

Landing back at your own base without beating the final boss
(manual or auto-land) shows PAUSE only, with no mission text;
press P to take off again. Beating the final boss and landing to
a stop shows MISSION SUCCESS +1000 and the screen stays PAUSE,
prompting F5 to reload and restart, with no return to aircraft
selection. Online, PAUSE stops only you; P2 keeps flying and is
notified, and an F5 restart goes offline so you must reconnect.

沒有擊落最後魔王、回到自己基地降落停穩（手動或自動降落都
算）只顯示 PAUSE，不做任務達成描述，按 P 重新起飛。打完
最後魔王降落停穩顯示「任務成功 +1000」，畫面 PAUSE 並提示
按 F5 重新整理重啟遊戲，不回戰機選擇。連線時 PAUSE 只停
自己，P2 繼續飛並收到通知；F5 重啟會離線，需重新連線。

## Thanks / 致謝

Thanks to the retro recompilation predecessors whose work inspired
the method: rusty-bin, m68krecomp, Arcade Foundry, RetroRecomp,
and the System 21 research community. Concepts only; no
predecessor code is included.

感謝啟發方法的 retro recomp 前輩：rusty-bin、m68krecomp、
Arcade Foundry、RetroRecomp 與 System 21 研究社群。只學概念，
未包含前輩程式碼。

Afterburner flames follow throttle in four stages (none / lit / flame / full) on all three jets and jet bosses.
後燃器火焰依油門分四段（無／微火／有火焰／全開），三主角機與噴射魔王一致。

Performance pass: frustum culling, GPU instancing, transparency
sorting, fixed-step interpolation and audio caps; gameplay unchanged.
效能優化：視錐剔除、GPU instancing、透明排序、固定步插值與
音訊上限；玩法規則不變。
