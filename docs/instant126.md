# Falcon Instant126 說明（2026-12-22）

## 結論先行

建築／船隻小多邊形這一輪還是沒有畫出來，也還不能宣稱起飛；但未畫的根因已經從三個候選縮小到一條證據鏈：detail 設定不是問題（實測是最高等級），MAPOBJ cell 選擇與載入不是問題（玩家下方 cell 有資料、形狀有載入），真正的閘門在原版 scenery 繪製鏈本身——大部分航段原版鏈依地形等級直接只畫地形，唯一開啟物件繪製的時段裡，49 筆物件又全部被原版 culling 判定為不可見，所以物件多邊形入口一次都沒有被呼叫。下一步要查的是 transform／clip 的輸入為什麼讓全部物件都被判不可見，而不是再查 detail 或 cell。

## 這一輪查到的事實

第一，detail 是最高等級，不是關閉。設定檔裡對應的值換算後 detail 等於 0，也就是 MAXIMUM；setter 全程只被呼叫這個值，getter 在 tick37371 之後才開始被 scenery 鏈讀取。所以 Instant125 懷疑的「detail 太低」可以排除。

第二，MAPOBJ 的 cell 選擇有在工作。SMAPOBJ.IRQ 只有 16 個有效 cell（8 寬 grid 的 cols 2–5、rows 2–5），任務載入時 16 個 cell 的子記錄逐筆讀進 EMS，飛行中玩家下方的 cell 28 又多次重載，MAPOBJ 的 128 個形狀也讀進 conventional allocated segments。航線下方不是空檔，形狀資料有進記憶體。

第三，每 flip 的 slot12 仍恰好 22 筆，全部是地形色帶與固定位置的座艙／HUD，來源是地形 tile 迴圈（ret 1754:0f80 單一 caller），與 Instant124／125 一致，base run 精確重現 tick52001、driver 428530。

第四，scenery 鏈的閘門語意已經解開。res_1a3 每 flip 執行 transform（01a3:34f9）與 draw（01a3:3800）各一次；是否畫物件由 cs:ca 決定，而 ca 來自玩家下方地形等級 cs:[0x128]：等級大於等於 6 時 ca 開啟，等級小於 6 時 ca 等於開關值與等級奇偶的 AND。無鍵路線大部分時間等級是 2 或 0（偶數低地形），ca 為 0，draw 只走地形 tile 迴圈，這是原版鏈的行為，不是 culling 把物件全拒。tick37381 到 39696 之間等級變成 8，ca 開啟，c9 模式位元為 0x86，transform 的 64 筆批次變換（resident 0f54:871e）每 flip 執行，物件 draw 迴圈（38db／39c3）也確實進入、每 flip 跑滿 49 筆。

第五，開啟時段裡 49 筆物件全部被 culling 擋下。物件多邊形入口 24c5 以及它呼叫的 resident 0f54:4727、8786、8774 全程呼叫次數都是 0；逐筆 instrument 證實 38db 迴圈跑滿 49 筆、但每一筆的 record flag byte 都是 0x80（不可見），從未走到畫物件的分支。flag 是 draw 前的 pre-pass（473a）寫入的：它依四個頂點的 clip 值判定，任一頂點大於 95 就判不可見；實測座標／clip 表（ds:47a9）的值只有 0 與 128 兩種，每一筆物件至少有一個頂點是 128，所以全數被判不可見。pre-pass 用到的 self-modifying placeholder（0xabcd）在開啟時段有被原版鏈正確 patch（473f=2f4e、4742=264f 等），lifter 的 readback 有生效，這一段不是 SMC 凍結造成的。

## 卡點與下一步

卡點在 transform／clip 輸入：為什麼開啟時段裡每一筆物件都有頂點被判在視野外。候選有三個，一是玩家位置／姿態欄位與 scenery 鏈讀到的不一致，二是 transform 矩陣或 64 筆頂點表的填寫來源有一段沒接上（表內容呈現 0／2／3／10／128 的重複 pattern，是任務載入時由 overlay 程式生成的，是否為正確內容需要對照），三是這段航線與高度下原版真的就沒有物件可畫，需要用 DOS oracle 或既有 capture 對照同場景原版的 span 數來判定。下一步依序是：先對照 oracle 確認原版同場景應不應有物件多邊形；若應有，再逐項核對 34f9 的玩家位置 dword、heading 欄位與 871e 的 clip bitmask 輸出；若原版也沒有，則換一條會經過高等級地形且低空的路線再驗證，而不是改 culling。

## 產出與邊界

本目錄只有自寫的 probe 腳本（tools/probe126.py）、診斷 patch（tools/scene126-diagnostic.patch，對 Instant123 pristine tools 的 diff，含 Instant125 的 scene 診斷與本輪 F126 診斷，全部 env-gated、host only）與本說明；沒有遊戲檔、generated code 或截圖。診斷 instrument（包含對 res_1a3 header 的逐筆計數）只在本機 /tmp 使用，沒有當成正式版，也沒有推 GitHub。
