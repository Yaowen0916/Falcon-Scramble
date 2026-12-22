# Falcon Instant133 說明（2026-12-22）

## 結論先行

簡報鏈走完了：sec49（選擇値 7）→ sec50（9）→ sec51（10）→ sec32 → sec52 → sec65 機庫（LOAD ARMAMENT，點 TAKEOFF）→ sec48 簡報載入鏈自然開啟 KUWAIT.MFI（tick17828），13 槽填好、slot12=gmdata，GMDATA／SMAPOBJ.IRQ／MAPOBJ／ALT.IRQ 都自然開啟，進到飛行載入（COCKPIT tick20880 開啟）。但飛行段只 flip 2 次、slot12 多邊形呼叫 0 次，guest 在 tick21860 以 exit code 0x81 自行結束，所以跑道 slot12 物件筆數仍量不到（量到的是 0，因為飛行迴圈沒轉起來），還沒起飛，建築／船隻沒有畫出證據，culling 沒改、沒有診斷填槽。

## 繪圖迴圈根因（Instant132 停點）

不是 a25d 內部無限迴圈。sec51 主迴圈在 sec51 offset 0x104：呼叫 sec29 entry 0xa25d 重繪地圖、poll 輸入、沒事件就跳回 0x104 重繪；每次重繪的 resident blit 很貴，host tick 前進極慢，點擊時機（script132 的 tick12860／15460）與 sec51 實際就緒時機錯開就看起來像停住。對照 sec50／sec51 進 a25d 的欄位（tools/patch_f133.py 的 F133 log）：兩者幾乎相同——121c=2、121e=0、1220=0xff、1222=0、1224=0、142a=0、1216=2、1218=1，3f9e 表 122=f71d、124=f667、126=0、128=0、12e=e556、130=e334、132=0、136=0、13a=2、14e=0xc、tab158 前十個 4000 1554 0800 0333 0148 0088 0041 0041 6880 801e——唯一差異是 1234（sec50=2、sec51=5，畫面編號）。a25d 本身有返回（sec49 tick6622、sec50 tick7741、sec51 tick10340 各進一次）；resident 0xf54:0x5298 是地圖 blit 的數學／搬移 helper，si 以 0x200 步進是 blit 列步進，不是計數來源。解法是 host 時間加速：FALCON_FARCALL_TICK=20、FALCON_FARCALL_TICK_AFTER=7800（sec49 點擊完成後才加速；AFTER=6000 會讓 sec49 點擊被吃掉，已驗證不行），點擊就能在 sec51 就緒後送達。

## 這一輪走通的鏈

script133b.txt 路線：FORM（284,164）→ COMMIT（290,194）→ pilots（265,176）→ sec49 前進（265,140）tick7660 選擇値 7 → sec50 前進（265,176）tick10260 選擇値 9 → sec51 前進（265,193）tick12860 選擇値 10 → sec32 entry 0x1731 → sec52（PILOTBKG.BIN／PLANE.BIN／KUWAIT.IPL）→ sec52 前進（265,193）tick15060 → sec65 機庫（HANGAR.BIN／BUTTON2／PYLON／AIM9P.BIN，文字 LOAD ARMAMENT／TAKEOFF 在 242,121）→ TAKEOFF（265,125）tick17560 → sec48（seed 0xc8b）→ KUWAIT.MFI tick17828 → GMDATA tick18118、SMAPOBJ.IRQ／MAPOBJ／ALT.IRQ tick18120 → 飛行載入（SOBJECTS／ILS.IRQ／AIRVARS／FMENU.DEF／COMED.IRQ／COCKPIT tick20880）→ ISLDAT.IRQ tick21852 重開後 guest exit 0x81（tick21860）。途中 seed：sec64／65／66／56 跳表全表（tools/tables.py 掃 2e ff a7／9f 跳表、每表取 24 入口，sec53 表有壞入口不要用）、sec48 0xc8b；累積入口在 tools/added133.json。

飛行段量測：driver 總呼叫 6283、flip 2、slot12 多邊形 0、slot74 0、S126HIST12 max=0；畫面文字出現 CAN NOT OPEN FILE／CAN NOT READ FILE，trace 顯示 KUWAIT.AMO／KUWAIT.SHP 開檔失敗（cf=1，vfs 裡沒有這兩個檔，是否原版可缺待查）與 COCKPIT 讀到 EOF 後再讀 2 bytes 失敗（handle 0xa5、cf=1）。下一步先查 exit 0x81 的來源：對照 Instant Action 飛行段同位置 COCKPIT 讀取總量與 exit 路徑，分清是缺檔（KUWAIT.AMO／SHP）、COCKPIT 尺寸不符（F-16 版與 COCKPIT.F18／MIG 的選擇），還是飛行迴圈 tick／IRQ 沒接上（本路線飛行開始 tick20623，run133 的 IRQ112 設定是 AFTER_TICK=25950、KEY113_OFFSET=4200，都是 Instant Action 時機，Campaign 路線要重新校準）。slot12 入口仍為 0 的原因目前是飛行迴圈沒轉，不是 culling 判定，transform／clip 現在查沒有意義。

## 重建與重跑配方

工作區 /tmp/f133（symlink 到本目錄 hidden_local/f133，因為 /tmp tmpfs 只有 512M 且被其他工作佔用；hidden_local 是本機工作區，不交付）。重建：native/tools 用 Instant123 hidden_local/tools，依序套 Instant126 scene126-diagnostic.patch、Instant129 f129-diagnostic.patch、Instant130 f130-diagnostic.patch（先用 tools/normpatch.py 把 patch 路徑正規化成 tools/<檔名> 再 patch -p0，全部乾淨套上）、Instant132 patch_lret_sentinel.py、本輪 tools/patch_f133.py（F133 診斷 log，env FALCON_F133=1），build_harness.py 的 GEN 加 'sec5extra'。native/work 用 symlink 連 Instant54 gen26 的 *_lifted.h／*_tu.o，覆蓋 res_1a3／res_7f7／res_be7（Instant123 gen123）、resident（Instant120 gen120，disp8 SMC 修正）、sec5slice header（gen123 拼接版，刪 .o 重編，約 7 分鐘）；sec5extra 用 Instant125 gen_sec5extra125.py 重生（ins 7885、unsupported 0）；lift_runtime.h 的 mtime 設舊，避免 build_harness 全重編。seed：tools/added133.json 放 /tmp/f133/added.json，tools/seed.py 逐段跑 sec29（lean，ins 40368）／30／32／48／49／50／51／52／56／64／65／66，再 build_harness.py --work work --out native/menu_harness133 --jobs 2。重跑：tools/run133.py "$(cat tools/script133b.txt)" <tag> 240 FALCON_F129=1 FALCON_LRET_SENTINEL=1 FALCON_FARCALL_TICK=20 FALCON_FARCALL_TICK_AFTER=7800 FALCON_STEP_LIMIT=8000000000（run133 內含 Instant131 的 SCENE124／125／126、BUF91、HORIZON_HOST、ATT110、KEY111／113、IRQ112、ENT115、RELOAD_ON_RETURN 等 env）；撞未 lift 入口用 tools/loop133.py 自動 seed 續行（script133.txt 是含重複 TAKEOFF 點擊的探索版，正式量測用 script133b.txt 單次 TAKEOFF）。

## 產出與邊界

本目錄 tools/ 只有自寫 script／patch／seed 表（seed.py、probe133.py、run133.py、loop133.py、tables.py、patch_f133.py、normpatch.py、script133.txt、script133b.txt、added133.json）與本說明；沒有遊戲檔、generated code 或截圖，只用 Chang 自己的檔案在本機執行。未推 GitHub。
