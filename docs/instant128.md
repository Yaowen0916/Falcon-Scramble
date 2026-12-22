# Falcon Instant128 說明（2026-12-22）

## 結論先行

任務模式（Campaign）推過了，機場物件在 DOS 原版確認存在，但 native 還沒進到飛行段驗物件入口，還沒起飛。原版 Campaign 跑道畫面有跑道與左側地平線上的橘色機場建築，SPD 0000、ALT 00012、HEADING 090——這是 Instant127 要找的「原版確定有物件」場景。native 同路線補了一個未 lift 入口後能走完簡報載入（KUWAIT.MSC／IPL／MAP 都開了），但停在任務檔名預留字串 `12345678.000`，飛行段沒進去，所以 slot12 物件筆數這輪量不到，不能判定 culling 或 transform 有錯。

## DOS 原版證據

- DOSBox + Xvfb，Chang 自備 `FALCON3.zip` 只解到 `/tmp` 執行，未散布、未上傳；截圖只留在 `/tmp/f128/shots/` 私人對照，不進交付、不上 GitHub。
- 路線：War Room → FORM（284,164）→ COMMIT（290,194）→ pilots（265,176）→ runway（265,193），進座艙跑道畫面：跑道在前方、橘色機場建築在左側地平線，SPD 0000、ALT 00012、HEADING 090、MIL、FLARE/CHAFF 99。
- 之後按 4／6／3、油門 `=` 四次、W 解輪煞，15 秒後畫面仍 SPD 0000（引擎／油門程序還沒走完），不宣稱滑跑或起飛；機場建築全程可見。

## native 證據

- Campaign 腳本（FORM→COMMIT→pilots→runway 點擊）第一停點是未 lift 入口 `target_not_lifted_sec30_pc=0x243a`（tick3070）；seed 該入口（sec30 +0x243a，entries 8978、ins 8993、unsupported 0）重編 harness 後，路線推進到 tick10810：KUWAIT.MSC／IPL／MAP、MISSION.DMP 都開過，簡報 flip 102 次。
- 停點是開檔 `12345678.000`——任務檔名槽的預留字串沒被寫入真檔名，guest 之後不再推進（300 秒 host timeout，tick 停在 10810）。加密點擊節奏（tick2000／3000／4000 連點）同停點、提早到 tick6007，不是少點一步，是檔名槽寫入路徑沒接上（與 Instant58–68 Red Flag 同型停點）。
- 因為沒進飛行段，SCENE126 的 slot12 統計這輪是 0（S126HIST12 max=0），物件多邊形入口呼叫次數量不到；Instant126「49 筆全被 culling 判不可見」仍與 Instant127 原版同航線一致，不要改 culling。

## 下一步

查任務檔名槽寫入者：Campaign 簡報完成時誰把真任務檔名寫進 `12345678.000` 那個槽（對照 DOS 原版同流程的開檔序列），接上後 native 進跑道飛行段，再量 slot12 物件筆數與物件入口呼叫——原版跑道有建築，native 入口若仍 0 次，才查 transform／clip 輸入。

## 產出與邊界

本目錄只有自寫的 oracle／probe／seed 腳本（tools/oracle128.py、probe128.py、seed_loop.py）與本說明；沒有遊戲檔、generated code 或截圖。未推 GitHub。中途環境重啟清掉 /tmp 一次，oracle 與 native 路線都已重跑確認，結論以重跑結果為準。
