# Falcon Instant131 說明（2026-12-22）

## 結論先行

/tmp 工作區已完整重建，Campaign 簡報鏈自然走過 sec49 與 sec50、進到 sec51，但 sec51 初始化開到空檔名後進原版 fatal error 等待，簡報鏈還沒走完，戰區 .MFI 還沒自然開啟，13 槽仍是預留字串，跑道 slot12 物件筆數與物件多邊形入口次數仍量不到，也還沒起飛，culling 不要改。這不是診斷填槽或強制返回，sec49、sec50 的前進都是原版鏈自己走的；下一個停點明確縮小到 sec51 第二次開檔的 ds 被洗成 0x0008。

## 這一輪查到的事實

第一，重建路徑確認了：底層 tools 用 Instant123 的 hidden_local/tools（已含 Instant110–123 累積修改），再依序套 scene126、f129、f130 三個 patch，全部乾淨套上、零 reject；work 用 gen26 的 lifted header 與 .o 連結，覆蓋 gen123 的 res_1a3／res_7f7／res_be7，sec5slice 用 gen123 拼接版 header 重編，sec5extra 用 Instant125 腳本重生（ins 7885、unsupported 0）。seed 方面補了 sec30 的 0x243a（entries 8978、ins 8993，與 Instant128 數字完全一致）、sec49／50／51／52／32 跳表（Instant130 的 seed130 表格）、sec29 的 0x282 與其他 6 個 far 入口加 0x27db–0x28a0 區間全部指令邊界，sec29 指令數 40178 與 Instant130 最終數字完全一致，證明重建與遺失的工作區等價。

第二，點擊路線與時機確認了：FORM（284,164）→ COMMIT（290,194）→ pilots（265,176）tick6560 生成任務，sec49 輸入迴圈 tick10804 才就緒，太早點前進列會被初始化吃掉；tick12060 點 sec49 前進列（265,140）得到事件 0x34、選擇値 7，tick12140 sec49 返回、sec48 續行進 sec50。sec50 第一個停點是未 lift 入口 sec29 pc=0x40b，補 seed 後 tick14560 點 sec50 前進列（265,176）得到選擇値 9，tick14640 返回，sec48 再進一次 sec50，tick17060 再點前進列，tick17140 sec48 進 sec51。也就是實際鏈是 sec49→sec50→sec50→sec51，之後依 sec48 反組譯才是 sec32／sec52（0x88e）與簡報加載入器段（0x957 起），任務書寫的 sec32 座標要等 sec51 前進後才用得上。

第三，sec51 的停點有完整證據：sec51 entry tick17140 先開 SQUAD0.CAM 與 KUWAIT.IPL 成功，第二次開檔 ds=0x0008、dx=0x0002、檔名為空，之後畫 fatal error 對話框等待按鍵，tick19560 的點擊讓 guest 直接結束程式。對照組 sec50 同位置開檔 ds=0x5e7b 正常，sec51 入口 si=0x48a0、di=0xa9a0 是上一畫面留下的 far pointer 殘値，懷疑 overlay 同址覆寫後某個 far pointer 表被洗掉，與 Instant130 的 reload 根因同型，但還沒證明是哪個表。已排除的項目不要重做：點擊座標與事件編碼正常（選擇値 7 與 9 都正確成立）、不是少點一步、不是未 lift 入口（停點前沒有 target_not_lifted）、FALCON_FARCALL_TICK 加速開關開與不開都停在同一個空檔名。額外試了 sec50 先點選擇値 0 那列，連續撞到 sec29 未 lift 入口 0x347（已 seed，sec29 ins 增至 40324）與 0x18e45，該支線未走完，不確定先選列是否必要。

第四，量測數字如實記錄：全程 slot12 仍為 `12345678.000`，.MFI 從未開啟，S126HIST12 max=0，slot12 物件筆數與物件多邊形入口次數這輪仍為 0 且量不到原因已確定是還沒進飛行段，不是 culling 判定，transform／clip 現在查沒有意義。

## 下一步

先查 sec51 第二次開檔的 ds 來源：對照 DOS 原版同畫面第二次開的檔名與 ds:dx，找出 native 哪個 far pointer 表在 sec50→sec51 的 overlay 覆寫或 reload 時被洗成 0x0008，修好後點 sec51 前進列（265,193）選擇値 10，依 sec48 鏈走 sec32／sec52 到 0x957 簡報段，確認 resident 清單載入器自然開戰區 .MFI、13 槽填好，再進跑道量 slot12 物件筆數與物件多邊形入口次數，入口仍為 0 才查 transform／clip，不要改 culling。重跑配方：tools/seed.py 累積補入口（added131.json 是目前累積表，含 sec29 的 0x347）、tools/script131.txt 點擊路線、recipe 加 FALCON_RELOAD_ON_RETURN=1 與 FALCON_FARCALL_TICK=200（AFTER=12000，只加速等待迴圈的 host 時間，不改 guest 邏輯）。

## 產出與邊界

本目錄只有自寫的 seed／probe／run 腳本（tools/seed.py、probe131.py、run131.py、loop131.py）、累積入口表（tools/added131.json）、點擊 script（tools/script131.txt）與本說明；沒有遊戲檔、generated code 或截圖，只用 Chang 自己的檔案在 /tmp 執行。未推 GitHub。
