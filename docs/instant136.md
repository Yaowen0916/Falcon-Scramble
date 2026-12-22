# Falcon Instant136 說明（2026-12-22）

## 結論先行

0x633B 不是被多邊形 workspace 覆寫的 return 位址，也不是 alias 正規化丟失，而是 stack 上保存的 DS 值，被重複執行的一段 clip 鏈當成 return 位址 pop 掉。根因在 host 的 IRQ8 遞送：IVT8 指向 resident handler 0x33D6 時，deliver_irq 用真實的中斷 return 框（被中斷的 cs:ip）執行 handler，lifted iret 因此在 handler 呼叫內部繼續跑被中斷的主線；等這條巢狀主線跑完回到 host，外層 lifted 程式又從同一個位置再跑一次，但 stack 已經前進，於是 A24E 到 A274 這段被以錯誤的 stack 框重跑，A274 的 ret pop 到保存的 DS 值 0x633B，dispatch 落到 0x633A 的 call 指令中間而失敗，而且這個失敗被上層吞掉後重複了 469 次。修正方式是比照 Instant112 的 redirect 路徑，resident IRQ8 handler 改用 sentinel 中斷框（cs=0xFFFF）遞送，結束後恢復 sp、ss 與暫存器，env 開關是 FALCON_F136_IRQ_SENTINEL=1，patch 在 tools/patch_f136_irq.py。加上修正後 flip 從 2 增加到 36，slot12 多邊形呼叫從 476 增加到 733，driver 總呼叫從 6742 增加到 8343，飛行迴圈開始持續轉了；但還沒起飛，建築是否畫出仍未確認，culling 沒有改，也沒有 seed 0x633B 或重生 seed_resident header。

## 證據

診斷 patch tools/patch_f136.py 在 resident clip 鏈關鍵 label（151B、A1B7、A233、A248、A254、A26C、A274 等）與 dispatch 入口記錄暫存器和 stack，env FALCON_F136 是 tick 門檻。正常的前 6 個多邊形在 A26C 時 stack 頂是正確的 return 位址 0xA1B5，其下才是保存的 DS 值 0x633B，A274 ret 正確回到 A1B5 pop ds。之後第一次壞掉的 A26C，sp 從 0xB71A 變成 0xB73E，stack 頂直接是 0x633B，cx 是 0x00DB；dispatch log 顯示這段是從 pc=0xA24E 進來的，前一條指令 ip=0x33FE，也就是 IRQ8 handler 的 iret（0x33FD）把執行送回被中斷的 A24E。A24E 是 call 0x27F0，進來時 stack 頂是保存的 cx、其下是保存的 DS，正是 A248 push cx 之後被中斷的框；巢狀主線先跑完一遍並把 stack 推前，外層再重跑 A24E 到 A274，ret 就 pop 到 0x633B。之後每一輪重跑的暫存器凍結在 ax=0xE8F2、cx=0xA274 等垃圾值，dispatch fail 共 469 次，slot12 的 476 次裡有 470 次是這種重跑造成的 horizon span 呼叫，不是正常飛行畫面。對照組 diag3（同配方、不加修正）停在 tick18456、flip 2、slot12 476，與 Instant135 完全相同；修正組 fix1（只多加 FALCON_F136_IRQ_SENTINEL=1）走到 tick18659、flip 36、slot12 733、slot73 46 次、slot74 598 次，S126HIST12 從 max=0 變成 max=52（每 flip 最多 52 次 scenery slot12，分布是 52 次的 flip 有 11 個、7 次的有 23 個、0 次的有 2 個），SCENE124 最佳非 horizon 像素 33768（flip 2、page 1），表示畫面已有 horizon 以外的內容，但這不足以宣稱建築或船隻畫出，仍需之後對照畫面確認。Campaign 路線這輪沒有 entity、油門、位置的量測 log，所以不宣稱起飛或位置更新。

## 下一個停點

修正後的新停點是 tick18659 的 target_not_lifted_sec12_pc=0xF41，經 subsegment 0084:0013 進入，cs=65DB、ip=0311、sp=B752，loaded sections 變成 2,5,6,12,30。下一步查 sec12 pc 0xF41 是哪個入口、是否同型 IRQ 巢狀問題（IRQ9 resident handler 0x5C0D 目前仍用真實 return 框，值得一併檢查），修好後量 flip 是否繼續增加、slot12 與 S126HIST12 是否同步成長，並補 entity、油門、位置量測，之後才校準 Campaign 的 IRQ 與鍵盤時機。

## 重跑配方

hidden_local/f136 是 Instant135 的 f135 複本，resident header 已套 tools/patch_f136.py 診斷，tools/menu_runtime.h 已套 tools/patch_f136_irq.py 修正（env 開關控制，關掉即對照組）。重編在 hidden_local/f136 跑 python3 tools/build_harness.py --work work --out menu_harness136 --jobs 2，只改 host 約 6 秒，改 resident header 約 1 分 32 秒。重跑 tools/run136.py "$(cat tools/script136.txt)" fix1 300 加 FALCON_F129=1、FALCON_LRET_SENTINEL=1、FALCON_FARCALL_TICK=200、FALCON_FARCALL_TICK_AFTER=7800、FALCON_STEP_LIMIT=8000000000、FALCON_F134=1、FALCON_F134_TICK=18000、FALCON_F134_SEC2CHAIN=1、FALCON_F135=1、FALCON_F136=18452、FALCON_F136_IRQ_SENTINEL=1，約 189 秒到新停點；拿掉最後一個 env 就是對照組 diag3，約 202 秒停在原停點。tools/ 只有自寫 script 與 patch，無遊戲檔、generated code、截圖。未推 GitHub。
