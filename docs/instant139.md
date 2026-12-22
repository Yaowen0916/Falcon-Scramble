# Falcon Instant139 說明（2026-12-22）

## 結論先行

實體表終止條件找到了，不是表尾 sentinel 被洗，是 tick18663 起換成另一條清單迴圈且參數錯位一字。正常飛行段（tick18463 起）每 tick 呼叫 resident 0x7949 共 12 次：實體表 4c8b:386f、stride 0x5c、count 0x10 遞減到 1（跳過 4 個未啟用實體），stack sp=b73e，參數依序 callback 335f:0d42、ptr、seg 4c8b、count、seg 4c8b、seg 4c8b、far 2740:1c04。sec12 在 tick18659 載入、sec5 entry 0x1f9d0（ax=2）在 tick18661 執行後，tick18663 起同一 call site 09a3:0fce 的參數變成 callback 4187:0a12、ptr 00a2、count ffff 遞減、seg 4c8b、seg 4c8b、far 2740:07e2，sp=b740，比正常少一字；ptr 每步 +0x3a、count 從 -1 往下減，永遠不會到 0，所以掃 1812 次到 ptr 8280 才讀到垃圾 pointer 落 pc=0x5。ptr 00a2 在 4c8b 指向的不是實體紀錄（內容是程式/字串區，含 HEADING/FEET/VIEW/ZOOM 字串），正常實體紀錄開頭是 id 加 far pointer。OBJFLAGS 同時 byte+8 由 00 變 1e（16 筆全變）。還沒起飛，建築未確認，culling 未改，flip 仍 36、slot12 736、tick18742 停點與 Instant137/138 逐項相同。

## 判斷與下一步

參數少一字加上 sp 差 2，指向 sec12 進入/返回時 stack 不平衡（lret sentinel 補償可能吃掉或多留一字），或 sec5 0x1f9d0 初始化把迴圈變數（base/count/stride）寫壞。下一步量 sec12 entry 0xf41 前後與返回時的 sp 對照正常 overlay 返回，並查 0x1f9d0 寫入的 DGROUP 變數；不要 seed pc=0x5，也不要在 host 端硬把 count 改回 16。

## 重跑

tools/run139.py "$(cat tools/script139.txt)" ent 340，加 FALCON_F129=1、FALCON_LRET_SENTINEL=1、FALCON_FARCALL_TICK=200、FALCON_FARCALL_TICK_AFTER=7800、FALCON_STEP_LIMIT=8000000000、FALCON_F134=1、FALCON_F134_TICK=18000、FALCON_F134_SEC2CHAIN=1、FALCON_F135=1、FALCON_F136=18650、FALCON_F136_IRQ_SENTINEL=1、FALCON_F137_IRQ9_SENTINEL=18000、FALCON_DS28_WATCH=18460，約 205 秒。hidden_local/f139 是 Instant137 tools 副本加 STACK7949IN 深 stack 與 ent bytes log（menu_runtime.h），work 連結 Instant137 的 lifted 物件。log 在 hidden_local/f139_run/i139_ent.err。未推 GitHub，無遊戲檔。
