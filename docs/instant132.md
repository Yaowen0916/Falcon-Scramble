# Falcon Instant132 說明（2026-12-22）

## 結論先行

sec51 第二次開檔 ds=0x0008 的來源已查明並修好：不是 far pointer 表被 overlay reload 洗掉，而是 lifter 的 `lret` 同段 dispatch 誤判。修法（host only，env-gated）已驗證讓 sec51 正常開完 KUWAIT.IPL 與 KUWAIT.MAP、往下走進 sec51 初始化；但初始化在 sec29 entry 0xa25d 的繪圖迴圈停住，還沒到 sec51 前進列（265,193），戰區 .MFI 還沒開啟，13 槽仍是預留字串，slot12 仍量不到，也還沒起飛。culling 沒改，沒有診斷填槽。

## 根因（證據鏈）

sec43 entry 0x15 是 IPL 載入器：參數 8 是 IPL 記錄索引，它把戰區名（DGROUP:0x156a 的 Kuwait）加 `.IPL` 寫到自己段的 offset 2，開檔（ds=cs=0x5e7b、dx=2）、seek 到 8×0x300、讀 0x300 到 cs:0xc2、關檔，再呼叫 resident 0x5dc9／0x678d／0x616f 後 `lret`。診斷重跑（far/call/load/return 全記錄）證明第二次開檔就在同一次 sec43 呼叫之內、緊接在這三個 resident 呼叫之後，exec stack 是 1,30,48,51,43，沒有新的 section 載入或呼叫。

關鍵在 `lret` 的 lift 實作：return CS 落在自己 section 的位址範圍內時，它把 return IP 當成同一 runner 內的跳轉目標 dispatch。overlay 兄弟段共用 link segment 0x567b（sec43／48／49／50／51 都是），sec51 呼叫 sec43 的 return 是 0x5e7b:0x003d，而 0x003d 恰好是 sec43 內部一條指令邊界（檔名組裝的 cmp [si],0）。於是 sec43 沒有返回 sec51，反而用 epilogue 已還原的暫存器（di=0xa9a0、si=0x48a0、es=0x7069、ds=0x7207、bp=0x5e85）重跑了一次檔名組裝：di 從 0xa9a0 前進 10（檔名加副檔名長度，結束 di=0xa9aa）、si 走到 0x13、pop ds 彈到的不是 push cs 的值而是參數 8，所以第二次開檔 ds=0x0008、dx=2、檔名為空。對照組 sec50 呼叫 sec43 的 return 是 0x003c，不是 sec43 的指令邊界，dispatch 落空才正確返回 host，所以 sec50 一直正常。stack 裡的 a9a0／48a0／4866／cfa0 是上一畫面 frame 的殘值、0x0db1 是 sec50 出口呼叫 sec48 entry 0x2d33 的 return，都不是被洗掉的 far pointer；ax=2 與 sec50 的 ax=0x7069 差異也與此無關。

## 修法與驗證

修法在 host 的 call_section（tools/patch_lret_sentinel.py，套到 menu_runtime.h）：呼叫者 CS 等於被呼叫 section 的 link segment 加 base 時，把 stack 上的 return CS 換成 lifter 已有的 0xFFFF sentinel，`lret` 就返回 host 而不是在 callee runner 內 dispatch；不經 host 的段內 far call 保留真 CS，段內 dispatch 不受影響。env `FALCON_LRET_SENTINEL=1` 開啟，可 A/B。長期正解是在 lifter 裡用 host 呼叫深度區分跨段返回與段內返回，這個 sentinel 是等價的 host 側做法。

驗證（script131 路線加 sentinel）：sec51 entry tick14640，KUWAIT.IPL 開檔 ds=0x5e7b 正常，之後 reload sec51、KUWAIT.MAP 正常開啟，沒有空檔名 fatal。時機比 Instant131 早是因為 sentinel 也修掉了前面同型的 lret 誤判，sec49 輸入迴圈 tick6622 就緒、sec50 前進後直接進 sec51，不再多繞一次 sec50。接著撞到 sec29 未 lift 入口 0x49b0，查明是兩張跳表（表在 sec29 pc 0x4a53 與 0x4a75，入口 0x49ab／0x49b0／0x49b2／0x49b4／0x49b6／0x49bb／0x49c0／0x49c3／0x49ea／0x4a4f，見 tools/added132.json），一次 seed 全部入口後 sec51 初始化繼續往下走。

## 新停點與下一步

sec51 初始化走過 sec29 entry 0x17172、0x14830、0xc158 後，停在 sec29 entry 0xa25d（sec51 offset 0x104 的 lcall 0x24bf:0x353d）裡面：它近呼叫 0x859a／0x8872 的繪圖迴圈反覆呼叫 resident 0x5298／0x6863，si 以 0x200 步進循環、tick 不前進，host timeout／step limit 結束。sec50 同位置呼叫同一個 0xa25d 是正常返回的，差異在 sec51 的畫面狀態（DGROUP 0x1234=5 對 sec50 的 2 等）。下一步先對照 sec50／sec51 進 0xa25d 時的 DGROUP 欄位（0x121c／0x121e／0x1220／0x1222／0x1224／0x1234／0x142a）與 0x3f9e 段的 0x126／0x12e／0x132／0x158 表，找出迴圈計數來源；也要留意 sentinel 讓 stack 殘值與 Instant131 不同（sp 在 0xb6xx 而非 0x5exx），若計數來自未初始化記憶體，要分清是 sentinel 副作用還是原本就缺的初始化。修好後點 sec51 前進列（265,193）選擇値 10，依 sec48 鏈走 sec32／sec52 到簡報載入器，確認 .MFI 自然開啟、13 槽填好，再量 slot12；入口仍為 0 才查 transform／clip，不要改 culling。

重跑配方：Instant131 的 /tmp/f131 工作區加 tools/patch_lret_sentinel.py 套到 menu_runtime.h、只重編 host TU 連既有 objs，seed tools/added132.json 的 sec29 入口，env 加 FALCON_LRET_SENTINEL=1 與 Instant131 的 FALCON_RELOAD_ON_RETURN=1 等；tools/script132.txt 是配合新時機的點擊路線（sec49 前進 tick7660、sec50 前進 tick10260、sec51 前進 tick12860 點 265,193）。

## 產出與邊界

本目錄只有自寫 patch（tools/patch_lret_sentinel.py）、累積入口表（tools/added132.json）、點擊 script（tools/script132.txt）與本說明；沒有遊戲檔、generated code 或截圖，只用 Chang 自己的檔案在 /tmp 執行。未推 GitHub。
