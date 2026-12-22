# Falcon Instant138 說明（2026-12-22）

## 結論先行

36 flip 後的停點不是 overlay loader 載入下一段。resident 0x7949 是實體投影入口：以 ax 為索引查 0x47E8 表（ax*4+0x34）取得實體 far pointer，檢查實體旗標後呼叫 0x151B 投影裁切，0x151B 再 far call sec5 0xCC9A。重跑加 FALCON_DS28_WATCH=18000（其餘同 Instant137 配方，179 秒）結果逐項相同：tick18742、driver 8376、slot12 736、flip 36，還沒起飛，建築未確認，culling 未改。

## 證據

0x7949 從 tick18463 到 18712 共被呼叫 1937 次，每 tick 約 40 次，呼叫者固定 09A3:0FCE，stack 參數 si 單調前進並繞過 segment 一圈（386F→…→8280），前 1936 次都 rc=0 返回。最後一次 si=8280 時實體 pointer 已是垃圾值 ds=444E、di=554F（前幾次依序 ds=51CF/di=3922、ds=000B/di=000E），0x151B 內沒有再 far call sec5，之後 dispatch 落到 resident pc=0x5 未 lift，stack 含 554F 0040 FFFF 4C8B 444E 1949 799F 1754。也就是迴圈掃過實體表尾端還不停，讀到表外資料當實體 pointer。sec12 在 tick18659 載入（ds28 插值倒數到 0 之後）是迴圈中途發生的，迴圈之後還繼續跑到 18712 才壞，所以 sec12 文字輸入不是直接死因；但飛行段只轉 36 flip 就進 sec12、且實體表掃描不收尾，指向實體表計數或終止條件被 host 補償（loader_sync／sector restore）改壞，或表尾 sentinel 被覆寫。下一步查呼叫者 09A3:0FCE 的迴圈終止條件與實體表計數來源，對照 OBJFLAGS 全 ff（16 個物件旗標皆 ff）是否正常，不要 seed pc=0x5。

## 重跑

tools/script138.txt 同 Instant137 script。重跑用 Instant137 的 tools/run137.py 加 FALCON_F129=1、FALCON_LRET_SENTINEL=1、FALCON_FARCALL_TICK=200、FALCON_FARCALL_TICK_AFTER=7800、FALCON_STEP_LIMIT=8000000000、FALCON_F134=1、FALCON_F134_TICK=18000、FALCON_F134_SEC2CHAIN=1、FALCON_F135=1、FALCON_F136=18650、FALCON_F136_IRQ_SENTINEL=1、FALCON_DS28_WATCH=18000，log 在 Instant137 hidden_local/f137_run/i137_ds28.err。未推 GitHub，無遊戲檔。
