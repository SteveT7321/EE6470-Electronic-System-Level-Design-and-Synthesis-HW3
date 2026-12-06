# 2023 EE6470 HW3 — High-Level Synthesis of the Median and Mean Filter (Stratus)

| 目錄 | HLS 設定 | 重點 |
|---|---|---|
| `filter_base` | `BASIC`、`DPA` | 可合成的基本版本 |
| `filter_improved` | 另加 `FLAT_UNROLL` | 陣列攤平成暫存器；展開運算迴圈；限制主迴圈 latency |
| `filter_optimized` | 另加 `PIPELINE` | 再展開輸入迴圈，主迴圈 pipeline，II = 5 |

另有 `bambu/`：同一個演算法的 C 版本，用開源 HLS 工具 Bambu 合成（見下方「Bambu 合成」）。

三個版本的演算法與 testbench 相同，差別在 `stratus/project.tcl` 的 HLS 設定。`filter_optimized/Filter.cpp` 另外多了 `HLS_PIPELINE_LOOP`，只在定義 `II` 時生效。

## 結果圖

原生 SystemC 三個版本（base／improved／optimized）的輸出完全相同，都與 `reference/mm_reference.py` 逐位元一致（2026-12-06 在 Ubuntu 20.04 重跑）；Bambu 合成的 C 版本對同一張圖也逐位元相同。左：輸入（有椒鹽雜訊）；右：輸出；下排是紅框放大。白點被 median 去掉，mean 讓畫面稍微平滑；邊緣一圈略暗是因為影像外補 0（題目定義，參考模型也一樣）。

![lena](images/lena.png)

## 演算法與可合成的寫法

演算法同 HW1、HW2：每個通道先做 3×3 median，再對 3×3 個 median 做加權平均（`[[1,1,1],[1,2,1],[1,1,1]]`／10），影像外補 0。

- **資料流**：對每個輸出列 y，testbench 依序送出 x = −2 … W+1 的「一行 5 個像素」（列 y−2 … y+2）。每列第一個像素的 bit 24 設 1，filter 據此把行計數器歸零。每個輸出像素只需 5 個新像素（舊版 18 像素 buffer 的想法延伸到 5×5 視窗）。
- **Filter 每次迭代**：視窗左移一行，讀新的一行（5 次 `get()`），算新的一行 3 個 median，湊滿 5 行後做 mean 並輸出。
- **Median 用 19 次 compare-exchange 的排序網路**，不用 `std::sort`（不能合成）；mean 的累加器位寬 12 bit（最大 255 × 10 = 2550）。
- 迴圈都加了標籤（`loop_shift*`、`loop_read`、`loop_median*`、`loop_mean*`、`med9_loop`、`while_1`），HLS 設定用標籤指定要展開的迴圈。

> 修正說明：舊版 `filter_base` 使用未宣告的 `result[]`，無法編譯；三個版本的 mean filter 都沒有作用（同一個 median 乘 9 個權重再除 10）；`std::sort` 無法合成；資料流只送 3×3 視窗，不足以算出正確的 median + mean。

## 執行

```
# 原生 SystemC（不需 Stratus）
$ cd filter_base
$ make run          # out.bmp
$ make check        # 和 ../golden/lena_std_short_noise_golden.bmp 比對

# Stratus（工作站）
$ source /usr/cadtool/user_setup/01-cadence_license_set.cshset
$ source /usr/cadtool/user_setup/03-stratus.csh
$ source /usr/cadtool/user_setup/03-xcelium.csh
$ cd filter_base/stratus
$ make sim_B                 # behavioral simulation
$ make sim_V_BASIC           # 合成 BASIC 並做 Verilog simulation
$ make sim_V_DPA
$ cd ../../filter_improved/stratus  && make sim_V_FLAT_UNROLL
$ cd ../../filter_optimized/stratus && make sim_V_PIPELINE
```

## 驗證狀態

| 項目 | 狀態 |
|---|---|
| 原生 SystemC（`-DNATIVE_SYSTEMC`，sc_fifo 介面），三個版本 | **已實跑**：lena_std_short_noise.bmp（256×256）輸出與 `reference/mm_reference.py` 逐位元相同 |
| Bambu 合成＋Verilator RTL 協同模擬（`bambu/`），三種設定 | **已實跑**（Bambu 2026.11、Verilator 4.028，Ubuntu 20.04）：RTL 輸出與 C 參考實作一致；C 版本對整張 lena 與 `mm_reference.py` 逐位元相同 |
| Stratus 合成、`sim_B`、`sim_V_*` | **尚未實跑**（沒有 Stratus 授權環境）。`HLS_PIPELINE_LOOP`、`-DII=5`、`-post_elab_tcl` 的寫法參考課程 lab 與本 repo 舊版的 `FLAT_UNROLL_ALL_FAST` 設定，沒有經過工具確認 |

## 結果（跑完 Stratus 後填入）

| 版本／設定 | Area | Total run time（V sim） | Throughput（outputs/clock） | Avg. latency（clocks） |
|---|---|---|---|---|
| base / BASIC | | | | |
| base / DPA | | | | |
| improved / FLAT_UNROLL | | | | |
| optimized / PIPELINE（II=5） | | | | |

Area 在 `stratus/bdw_work/modules/Filter/<CONFIG>/` 的合成報告；run time、throughput、latency 由 testbench 在模擬結束時印出。

**理論下限（估算，非實跑）**：介面一個 cycle 只能傳一個像素，每個輸出需要 5 個像素，所以 throughput 最多 0.2 outputs/clock。256 列 × 260 行 × 5 像素 = 332,800 cycles，時脈 10 ns 約 3.33 ms。PIPELINE 設定的目標就是接近這個下限。原生 SystemC 模擬量到的 332,799 cycles 只反映 testbench 的送料速度，filter 在原生模式中沒有時序，不能當成合成結果。

## Bambu 合成（開源 HLS，已實跑）

沒有 Stratus，所以用 Bambu 合成同一個演算法，量出真實的 latency，給 HW4 的加速器模型使用。

- `bambu/mm_top.c`：頂層函式 `mm_col` 對應 SystemC `while` 迴圈的一次迭代：視窗左移、收一行 5 個像素、算 3 個新的 median，視窗湊滿後輸出一個像素。視窗與 median 存在 static 陣列，跨呼叫保留。
- `bambu/tb.c`：12×6 隨機影像、96 次呼叫；Bambu 先在軟體跑一次，再把同樣的呼叫送進 RTL 協同模擬，RTL 也要印出 `0 mismatches`。
- `bambu/host_check.c`：C 版本跑整張 lena，和 `reference/mm_reference.py` 比對（`run.sh` 每個設定都先做這一步）。

```
source <bambu 解開的目錄>/usr/settings.sh
BAMBU=bambu BAMBU_RTLIB=<rtlib32> bambu/run.sh            # BASE UNROLL UNROLL_4P
```

結果（`--clock-period=10`，即 100 MHz；latency 由 Verilator 協同模擬量到）：

| 設定 | 說明 | Latency／column（無輸出、有輸出） | 平均 | 估計面積 | FF | 估計 Fmax |
|---|---|---|---|---|---|---|
| BASE | 迴圈不展開 | 879、942 cycles | 926.25 | 13,573 | 657 | 100.0 MHz |
| UNROLL | 全部迴圈展開 | 69、71 cycles | 70.5 | 26,311 | 3,205 | 101.3 MHz |
| UNROLL_4P | UNROLL＋記憶體 4 port（`--channels-type=MEM_ACC_NN --channels-number=4`） | 35、37 cycles | 36.25 | 29,185 | 3,181 | 101.9 MHz |

- 每列 4 次無輸出（湊視窗）＋ 256 次有輸出。面積是 Bambu 自己的估計值（功能單元＋MUX），不能和 Stratus 的面積直接比。
- 展開之後瓶頸在 static 陣列的記憶體 port：UNROLL 增加到 4 port 後 latency 再減半。
- **Pipeline 做不到**：`-p=mm_col`（II=1）和 `-p=mm_col=5` 都失敗（`Function pipelining not possible`），因為每次呼叫都讀寫上一次留下的 static 視窗狀態。要做到 Stratus 版本預期的 II=5，得把視窗改成明確的移位暫存器，這裡沒有做。

