# Falcon Instant129 說明（2026-12-22）

## 結論先行

任務檔名槽的寫入者找到了，native 沒寫的原因也縮小到一條狀態鏈，但 native 還沒進到跑道飛行段，也還沒起飛。寫入者是 resident 清單載入器（Instant66／67 已查明：sec29 入口把戰區名加 `.MFI` 後呼叫 resident 84:457，把 13 個檔名填進 13 個槽，slot12 真檔名是 `gmdata`）；Campaign 路線全程沒有開過任何 `.MFI`，所以槽一直停在預留字串 `12345678.000`，不是 alias 覆寫洗掉，也不是未 lift 入口。沒開 `.MFI` 的原因是 sec49 畫面在 pilots 點擊時返回 2，sec48 因此直接退出，後面的 sec50／sec32／sec52 簡報鏈與 sec48:0xdbe 的 sec29 載入器呼叫整段被跳過。用 host 診斷把 13 槽依 KUWAIT.MFI 填好後，飛行載入確實往前走（GMDATA、SMAPOBJ.IRQ、MAPOBJ、ALT.IRQ 等都開了），但 tick10217 開到一個垃圾檔名後停住，還沒進飛行段，所以 slot12 物件筆數與物件多邊形入口次數這輪仍量不到，culling 不要改。

## 這一輪查到的事實

第一，Campaign 路線的 section 鏈已經完整記錄。COMMIT 點擊 tick3070 進 sec48 UI（sec30:0x243a seed 路徑），tick3112 進 sec49 畫面，pilots 點擊 tick6561 觸發任務生成（MISSION.DMP tick6597），runway 點擊後 tick10204 起走 sec48:0x265e → sec53 → sec30 → sec28 → sec3 → sec5，sec5 tick10211 開 slot12 的 `12345678.000`。整趟 sec50、sec32、sec52、sec29 入口與 resident 84:457 都沒有被呼叫，`.MFI` 從未開啟。

第二，跳過點在 sec49 的返回値。sec48 在 0x800 呼叫 sec49，0x808 檢查返回値等於 1 才繼續往 sec50（0x85a）、sec32／sec52（0x88e）與簡報繪製加載入器呼叫（0x957 之後到 0xdbe）走；返回値不是 1 就跳 0x230f 退出。sec49 輸入迴圈（0x19eb）裡，事件 [6869:0x122c]==0x32 且 [6869:0x1226]==1 時在 0x1a4b 把返回値設為 2。native 的 pilots 點擊、BRIEFING 列點擊（265,155）、提早移動 hover、短按壓（20 tick）與雙擊都得到同一個返回 2，sec48 退出後由 sec30 接手 runway 點擊直接進飛行載入，簡報鏈整段沒跑。DOS 原版同座標點擊能走完到跑道，所以差異在 native 的點擊事件編碼或選擇狀態（[6869:0x15d6] 選擇値與 [6869:0x1226] 動作値的成立方式），不是座標點錯，也不是少點一步。

第三，已排除的項目不要重做：提早點 runway（tick8000）只讓飛行載入從 tick10803 提前到 tick10204，仍沒開 `.MFI`；雙擊 pilots／runway、hover 停留、短按壓都同停點；[7069:0] 狀態字全程為 0，但 sec48 簡報段的載入器呼叫在 fallthrough 路徑上，不靠這個字成立，所以它不是擋住載入器的開關。Instant58–68 的結論（槽寫入者是 resident 載入器、sec56 只是照槽開檔、三個旗標不是開關）與本輪一致，沒有推翻。

第四，診斷填槽證明下游還有一站。host 診斷（FALCON_F129_POKE_MFI，tick6000 後依 VFS 裡的 KUWAIT.MFI 填 13 槽，只在 /tmp 使用）讓 slot12 變成 `gmdata`，飛行載入 tick10211 起依序開 GMDATA、SMAPOBJ.IRQ、MAPOBJ、ALT.IRQ、ALTPAL.IRQ、ISLDAT.IRQ、RA-DEC.DAT、MAINSEQ.DAT、FALCOBJ.BIN，tick10217 開到一個垃圾檔名後 guest 不再推進。也就是檔名槽接上後還沒到飛行段，下一個停點是這個垃圾檔名的來源（槽偏移、名稱緩衝被 alias 洗掉、或 Instant116 的 NAME116 同型問題），slot12 統計 max 仍為 0，物件入口次數量不到。

## 下一步

先查 sec49 點擊事件：對照 DOS 原版同畫面點擊時 [6869:0x1226] 與 [6869:0x15d6] 的値，找出 native 為什麼恆為動作 1，讓 sec49 返回 1 走完 sec50／sec32／sec52 簡報鏈，載入器自然會在 sec48:0xdbe 被呼叫。若先走診斷填槽路線，則查 tick10217 垃圾檔名的 ds:dx 與 caller。兩條路任一通到飛行段後，再量 slot12 物件筆數與物件多邊形入口呼叫次數；原版跑道有橘色機場建築，native 入口若仍 0 次，才查 transform／clip 輸入。

## 產出與邊界

本目錄只有自寫的 probe 腳本（tools/probe129.py、tools/run_camp.py、tools/run129.py、tools/oracle129.py）與診斷 patch（tools/f129-diagnostic.patch，對 Instant128 pristine tools 的 diff，全部 env-gated、host only，填槽診斷在執行時讀使用者自己的 .MFI，不含遊戲資料）與本說明；沒有遊戲檔、generated code 或截圖。未推 GitHub。中途 /tmp 磁碟一度寫滿（診斷 log 過大），清掉自有 log 後重跑關鍵路線，結論以重跑結果為準。
