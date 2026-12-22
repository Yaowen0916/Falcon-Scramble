# Falcon Instant127 說明（2026-12-22）

## 結論先行

DOS 原版同場景對照完成：Instant Action（Falcons/Kuwait）出生航向 270、ALT 7,800 ft、SPD 499，無輸入直飛 180 秒，原版畫面也沒有建築／船隻——左側水面逐漸退去，之後全程是單一平坦沙地色。180 秒後推桿下降，ALT 3,388 ft、pitch -45 度時全畫面仍是平坦沙地，沒有物件，隨後觸地 GAME OVER。所以 Instant126 在這條航線上「49 筆物件全被 culling 判不可見、物件多邊形入口 0 次」與原版同場景的呈現一致，不能據此判定 culling 或 transform 輸入有錯，也不要改 culling。還沒起飛，不宣稱起飛。

## 對照條件與證據

- DOSBox 0.74-3 + Xvfb，Chang 自備 `FALCON3.zip` 只解到 `/tmp` 執行，未散布、未上傳；截圖只留在 `/tmp/f127/shots/` 私人對照，不進交付、不上 GitHub。
- 路線與 native 相同入口：War Room 點 FORM（Falcons/Kuwait）→ INSTANT ACTION，出生 SPD 499、ALT 07800、HEADING 270。
- 每 5 秒截一幀共 36 幀（fly-005s 至 fly-180s）：地面區像素普查顯示主色只有沙地色（178,158,138）與水面色（73,105,207，水面約 60 秒後消失），其餘是座艙灰與 HUD；沒有建築／船隻的小多邊形色塊。90 秒與 180 秒幀目視確認平坦沙地、地平線、雲，無物件。
- 下降段：上箭頭推桿 2.5 秒，5 秒後 ALT 03388、SPD 0718、pitch -45，全畫面沙地無物件；10 秒 GAME OVER（觸地）。
- detail 對照：DOS 與 native 用同一份遊戲檔案與設定，Instant126 已實測 native detail 為最高等級（MAXIMUM），所以「DOS detail 較低才沒物件」不成立；兩邊同設定、同場景、都沒物件。

## 下一步

換路線驗證，而不是改 culling：選一條原版確定有物件的場景再對照 native——例如 Campaign 機場起飛段（跑道／機場建築）、或低空飛越海岸城市／港口（船隻）。先在 DOS 原版確認該場景物件可見，再讓 native 走同場景看物件入口是否被呼叫；若原版有、native 仍 0 次，才回頭查 transform／clip 輸入（34f9 玩家位置、heading、871e clip bitmask）。

## 產出與邊界

本目錄只有自寫的 oracle 腳本（tools/run_oracle127.py，DOSBox/Xvfb/xdotool 驅動與截圖）與本說明；沒有遊戲檔、generated code 或截圖。未推 GitHub。
