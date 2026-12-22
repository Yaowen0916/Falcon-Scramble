# Falcon Instant135 說明（2026-12-22）

## 結論先行

exit 0x81 已解（Instant134）：sec2 解壓 rc=0 返回少跑 manager stub 加 resident epilogue，ds 變 SS、COCKPIT header 讀錯 segment、關檔後再讀已關 handle，invalid handle 後 exit 0x81。修正 FALCON_F134_SEC2CHAIN=1 後 guest 不再 exit，slot12 多邊形呼叫 0→476，飛行段開始畫；flip 仍 2，飛行迴圈還沒持續轉，還沒起飛，建築未確認，culling 未改。

Instant135 加 F135RESFAIL 診斷重跑同停點：tick18456、driver 6742、slot12 476、flip 2，停 resident far entry 0x151b 內層 rc=-3，err=target not lifted resident pc=0x633b，cs=1754、ip=a275、ds=633b、es=4c8b、ss=7207、sp=b740，stack=00ec 000c 6996 6996 381f 09a3 4c8b 4c8b 1bf8 2740。0x633b 落在 resident 0x633a call 指令中間（預期 return 0x633d，差 2），不是合法入口，不要 seed 0x633b；seed_resident 重生 header 已證會破壞 sibling tail routing，不要用。下一步查 151b clip 鏈如何進 A262/A274 ret、return word 為何 633b（疑 stack 被多邊形 workspace 覆寫或 alias return frame 正規化丟失），對照 Instant Action 同段 stack/SS，修好後量 flip 是否持續增加、slot12 與 S126HIST12 是否同步成長，之後才校準 Campaign IRQ/鍵盤。

## 重跑配方

hidden_local/f135 是 Instant134 f134 複本加 tools/patch_f135.py 診斷（env FALCON_F135=1）。重跑 tools/run135.py "$(cat tools/script135.txt)" diag1 300 加 FALCON_F129=1 FALCON_LRET_SENTINEL=1 FALCON_FARCALL_TICK=200 FALCON_FARCALL_TICK_AFTER=7800 FALCON_STEP_LIMIT=8000000000 FALCON_F134=1 FALCON_F134_TICK=18000 FALCON_F134_SEC2CHAIN=1 FALCON_F135=1，約 153 秒到停點。tools/ 只有自寫 script/patch，無遊戲檔、generated code、截圖。未推 GitHub。
