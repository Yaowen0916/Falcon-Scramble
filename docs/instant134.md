# Falcon Instant134 說明（2026-12-22）

## 結論先行

exit 0x81 的根因查清了，不是缺檔、不是 COCKPIT 版本、也不是 IRQ 時機，而是 host 的 sec2 解壓返回鏈少跑了一段：飛行載入的解壓（sec2 entry 0xd01）正常返回（rc=0）到 overlay manager stub 1a80:0701 時，Instant17 的 guard chain 只在 rc=-3 垃圾 pc 出口才跑，rc=0 這條路沒有跑，於是 resident 0x7f91 的 epilogue（pop es、pop ds、lret）被跳過，ds 變成 SS（0x7207）、sp 少 8。COCKPIT 載入函數接著從錯誤的 segment 讀 header 第一字（讀到 0，正確值是 0x000c），seek 到檔案 offset 0、讀 2 bytes、再讀 12 bytes 就關檔；下一個載入再對已關閉的 handle（0xa5）seek 和讀取，DOS 回 ax=6、cf=1（invalid handle），原版清理後以 exit code 0x81 結束。把同一條 manager stub 加 epilogue 的 chain 模擬擴到 rc=0 出口（env FALCON_F134_SEC2CHAIN=1，tools/patch_f134b.py）之後，ds 正確恢復為 0x8070、seek offset 正確為 0x000c，guest 不再 exit，driver slot12 多邊形呼叫從 0 變成 476 次，飛行段開始畫了；但 flip 仍只有 2 次，隨即停在 resident 0x633b 未 lift 入口（經 0f54:151b trampoline 落到一條 call 指令中間），所以飛行迴圈還沒有持續轉起來，還沒起飛，建築／船隻畫出與否仍無證據，culling 沒改、沒有診斷填槽。

## 三個候選的排除證據

第一，缺檔 KUWAIT.AMO／KUWAIT.SHP 不是根因。Chang 的檔案清單裡五個戰區都沒有 .AMO／.SHP，只有 GLOBAL.AMO 與 LOCAL.AMO；原版在 tick17756 與 tick17813 開 KUWAIT.AMO／SHP 失敗後，自己建立 GLOBAL.AMO／LOCAL.AMO 並繼續走完整條簡報與載入鏈，飛行載入時 GLOBAL／LOCAL 還成功開啟兩次。畫面上的 CAN NOT OPEN／READ FILE 是 tick332 左右早期開檔失敗留下的文字，與飛行段 exit 無關。第二，COCKPIT 尺寸與版本不是根因。F-16 版 COCKPIT 是 97176 bytes，header 六個字是 000c、2f39、5e3e、be50、f1e2、f5f7，載入函數 seek 到 header[5]=0xf5f7 讀到的大小字是 0x1960，chunk 讀取總量 0x800×3+0x160=0x1962 正好對上，全部讀取都在檔案範圍內；Instant Action 同位置讀的是同一個檔案、同一個 header，差別只在 header 第一字讀回來的 segment。第三，IRQ 時機不是這個停點的根因。exit 發生在飛行載入段、飛行迴圈開始之前，是確定性的 invalid handle 失敗；把 IRQ112 的 AFTER_TICK 從 25950 改到 18000、KEY113_OFFSET 改到 0 重跑，停點、driver 總數 6742、slot12 476 次、tick18456 全部與修正版相同，證明這個停點與 IRQ 校準無關，IRQ 校準要等飛行迴圈持續轉起來之後才有意義。

## 根因的量測證據

tools/patch_f134.py 加的 F134DOS／F134RES log（tick18000 後記錄 resident DOS dispatch 與 loader 相關 resident 入口的 caller、暫存器與 stack）顯示：COCKPIT 開檔 handle 0xa5、header 讀入 0x8070:0，hdr0=000c、hdr10=f5f7 都正確；resident 0x7f91 入口 ds=8070、sp=b74e，返回後下一個 resident 入口 0x80eb 的 ds=7207（等於 SS）、sp 少 8，COMED.IRQ 載入也有同型現象。sec2 watch 顯示解壓入口 stack 是 manager stub 返回框（0701 2280、43aa 72e3、7f67 1754、7ea8 1754、72e3 8070、210f 2740），出口 rc=0、cs:ip=2280:0701、sp 停在 es／ds 框（72e3 8070），正是 Instant17 註解寫的「stub 與 epilogue 沒跑，loader 的 pop ds／ret 會吃掉錯誤的字」，只是這次出口是 rc=0 而不是 guard 處理的 rc=-3。修正後 F134CHAIN log 顯示兩次 chain 都跑完（COMED 與 COCKPIT 各一次，table ptr 0012→000c、ret 1754:7fb6），epilogue 後 ds=8070、es=4c8b、sp 正確，COCKPIT 第二段 seek 的 dx=000c、ds=8070，與 Instant Action 同位置一致。

## 對照數字與還沒通的部分

修正前（Instant133 runway1，FARCALL_TICK=20）：guest exit 0x81，tick21860，driver 總呼叫 6283，flip 2 次，slot12 多邊形 0 次，S126HIST12 max=0。修正後（fix1，FARCALL_TICK=200，所以 tick 數字較小、不可直接比 tick）：guest 沒有 exit，tick18456 停在 host 的 resident_entry_not_yet_classified，driver 總呼叫 6742，flip 仍 2 次，slot12 多邊形 476 次，S126HIST12 仍 max=0、count=0。slot12 的 476 次是 driver 呼叫計數，S126HIST12 量的是另一條 scenery 入口，兩者不要混為一談；flip 沒有增加，所以不能宣稱飛行迴圈持續轉起來，更不能宣稱起飛或建築畫出。新停點是 resident 0x633b：該處原始 bytes 是 0x633a 的 call 指令（e8 5e00）加 jae 與 lret，0x633b 落在 call 指令中間，不是合法入口，所以不要直接 seed 0x633b；本輪試過用 tools/seed_resident134.py 重生 resident header，會因 dispatch 接受集改變而破壞 sibling tail routing（tick159 就 branch_target_not_lifted），已還原原 header 並驗證 gen120 原檔與備份逐 byte 相同，這支工具不要再用來重生。下一步是查 0f54:151b trampoline 在 Campaign 飛行段的返回框：為什麼 callback 的 lret 落到 0x633b 而不是原版的 resident tail，對照 Instant Action 同段 trampoline 的 stack 與 overlay table 狀態，修好後再量 flip 是否持續增加、slot12 與 S126HIST12 是否同步成長，之後才校準 Campaign 的 IRQ／鍵盤時機。

## 重建與重跑配方

工作區 hidden_local/f134 是 Instant133 hidden_local/f133/native 的完整複本（tools 已套 patch_f134.py 與 patch_f134b.py，work 的 resident_lifted.h 是本機複本、不是 symlink，避免寫穿 gen120；其餘 lifted header 與 .o 沿用 Instant133 配方）。重編只要在 hidden_local/f134 跑 python3 tools/build_harness.py --work work --out menu_harness134 --jobs 2，host 修改只重連、約 9 秒；若 resident header 被動過，重編 resident TU 約 1 分 44 秒。重跑用 tools/run134.py "$(cat tools/script134.txt)" <tag> 300 加上 FALCON_F129=1、FALCON_LRET_SENTINEL=1、FALCON_FARCALL_TICK=200、FALCON_FARCALL_TICK_AFTER=7800、FALCON_STEP_LIMIT=8000000000、FALCON_F134=1、FALCON_F134_TICK=18000、FALCON_F134_SEC2CHAIN=1，約 152 秒跑到新停點；拿掉 FALCON_F134_SEC2CHAIN 就是修正前對照（會走到 invalid handle，host timeout 前 stderr 停在失敗的 seek／read，exit 本身在 Instant133 runway1 已量到）。tools/analyze134.py 可從 run 的 .out／.err 彙總 CASE、FLIPS、driver slot12 與失敗的 DOS 呼叫。注意 VFS 是可寫的，SQUAD0 等狀態檔會被每輪執行改寫，Instant Action 路線因此已走偏到簡報地圖，本輪 IA 對照用的是 Instant123 的既有 trace，沒有重跑 IA。

## 產出與邊界

本目錄 tools/ 只有自寫 script／patch（patch_f134.py、patch_f134b.py、probe134.py、run134.py、script134.txt、analyze134.py、disasm_res.py、seed_resident134.py）與本說明；沒有遊戲檔、generated code 或截圖，只用 Chang 自己的檔案在本機執行。未推 GitHub。
