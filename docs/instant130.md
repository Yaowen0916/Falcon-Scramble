# Falcon Instant130 說明（2026-12-22）

## 結論先行

sec49 返回 2 的根因找到了，而且 sec49 已自然返回 1、sec48 續行進 sec50，但簡報鏈還沒走完、.MFI 還沒開、還沒進跑道飛行段，也還沒起飛，culling 不要改。根因不是點擊座標或事件編碼，而是 overlay 同址覆寫後 host 沒有在返回時 reload caller section：sec48／49／50／32／52 共用 link segment 0x567b，sec49 內呼叫其他 section 後 guest memory 已是別人的 image，sec49 輸入迴圈（0x19eb）的跳表讀到錯誤位址、跳到 sec30 tail（pc=0x6870）直接進飛行載入，整段簡報鏈被跳過。開啟既有的 FALCON_RELOAD_ON_RETURN（Instant9 已證 overlay manager 返回時 reload）並補 seed 跳表入口後，sec49 自然進輸入迴圈、點擊選擇值 7 返回 1。

## 這一輪查到的事實

第一，sec49 返回値成立條件已從反組譯確認：事件 [6869:0x122c]==0x32（鍵盤）且動作 [6869:0x1226]==3 時設選擇値 [6869:0x15d6]=7 再分派；事件 0x34／0x36（滑鼠按壓／放開）且選擇値為 7，分派表 0x1ded 第 7 項（0x1cbe）把返回値設為 1；鍵盤動作 1（ESC）在 0x1a4b 設返回値 2，選擇値 6 返回 0。右側按鈕列選擇値由 poll 函數（sec29 0x11baa）依座標算出：x 在 204–315、y 每 16px 一列（di 列 y 在 di*16+20 到 di*16+35），選擇値就是列號 di。sec49 只分派 0–7，sec50 分派 0–9，sec51／52 分派 0–10，每個畫面的最後一列是前進鍵。

第二，沒有 reload 時的實測與 Instant129 一致：COMMIT 後 tick3112 進 sec49，pilots 點擊 tick6560 後 tick6597 生成 MISSION.DMP，之後 tick10804 sec49 以 pc=0x6870（sec30 tail）退出、sec48 返回 ax=0x7069，飛行載入開預留檔名 `12345678.000`，sec50／32／52 與 .MFI 載入器都沒被呼叫。開啟 reload 後停點先變成 sec49 pc=0x1e48（跳表 0x1ee0 第 0 項未 lift），證明跳表位址已讀對、只缺 seed。

第三，補 seed 後 sec49 自然走完：seed sec49 三張跳表（0x1ded 共 8 項、0x1ee0 與 0x1f7d 各 11 項）、sec50／51／52／32 的分派與繪製跳表、以及 sec29 跳表目標（0x27db–0x28a0 共 8 項，sec29 指令數 33740→37282，unsupported 0），工具在 tools/seed130.py 與 tools/seed29.py。實測 tick10804 sec49 進輸入迴圈等待（guest 游標停在 220,140，即選擇値 7 那列），點 (265,193) 得到事件 0x34、選擇値 10，超出分派範圍回到迴圈等待，證明事件編碼正常；改點 (265,140) 得到事件 0x34、選擇値 7，tick13140 sec49 返回 ax=1，sec48 立刻續行進 sec50。這不是診斷填槽或強制返回，是原版鏈自然走的。

第四，sec50 的下一個停點是未 lift 入口 sec29 pc=0x282（繪製函數入口）。已把 0x282 與掃描到的其他 6 個缺失 far 入口（0xd21f、0xfa22、0x10052、0x16106、0x16219、0x1d0df）一併 seed，sec29 指令數增至 40178、unsupported 0，編譯與 harness 連結都成功；但隨後執行 Campaign 路線時環境重啟、/tmp 被清空，該次執行結果沒有保存下來，所以 sec50 之後是否走完 sec32／sec52、.MFI 是否自然開啟、13 槽是否填好、跑道 slot12 物件入口次數，都還沒有驗證數字，不能宣稱已通。

## 下一步

重建 /tmp 工作區（tools 原始碼加 tools/f130-diagnostic.patch 的事件記錄、seed130.py／seed29.py 補入口、recipe 加 FALCON_RELOAD_ON_RETURN=1），用同一條點擊路線重跑：FORM（284,164）→ COMMIT（290,194）→ pilots（265,176）→ sec49 前進列（265,140）→ sec50 前進列（265,176）→ sec32 前進列（265,176）→ sec52 前進列（265,193）。若再停在未 lift 入口，照 seed29.py 的累積方式補 seed 重跑；走完簡報鏈後確認 resident 清單載入器自然開戰區 .MFI、13 槽填好，再量跑道 slot12 物件筆數與物件多邊形入口次數，入口若仍為 0 才查 transform／clip，不要改 culling。

## 產出與邊界

本目錄只有自寫的 seed 腳本（tools/seed130.py、tools/seed29.py）、診斷 patch（tools/f130-diagnostic.patch，env-gated、host only）、點擊 script（tools/script*.txt）與本說明；沒有遊戲檔、generated code 或截圖，只用 Chang 自己的檔案在 /tmp 執行。未推 GitHub。
