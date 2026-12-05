# 2023 EE6470 HW3 — High-Level Synthesis of the Median and Mean Filter (Stratus)

| 目錄 | HLS 設定 | 重點 |
|---|---|---|
| `filter_base` | `BASIC`、`DPA` | 可合成的基本版本 |
| `filter_improved` | 另加 `FLAT_UNROLL` | 陣列攤平成暫存器；展開運算迴圈；限制主迴圈 latency |
| `filter_optimized` | 另加 `PIPELINE` | 再展開輸入迴圈，主迴圈 pipeline，II = 5 |

三個版本的演算法與 testbench 相同，差別在 `stratus/project.tcl` 的 HLS 設定。`filter_optimized/Filter.cpp` 另外多了 `HLS_PIPELINE_LOOP`，只在定義 `II` 時生效。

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
