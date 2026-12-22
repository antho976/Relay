# Threads bench results

One line per committed run (`bench.py run --append`, or `bench.py report --append <file>`). Pass is over all
task-runs with its Wilson 95% interval; dev and holdout are the two splits (README, "Splits"). Seconds are the
median per task-run.

| date | name | model | variant | relay | runs | tasks | pass [95% CI] | dev | holdout | median s | file |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 2026-10-15 | baseline-qwen35-4b | Qwen3.5-4B-Q8_0.gguf | baseline | ff599ba7b1 | 3 | 111 | 74.5% [69.5, 78.9] | 73.2% | 78.2% | 16.6 | 2026-10-15-qwen35-4b-baseline.json |
| 2026-10-15 | final4-default | Qwen3.5-4B-Q8_0.gguf | small-model profile | ff599ba7b1+wip | 2 | 82 | 89.6% [84.0, 93.4] | 89.6% | – | 2.5 | 2026-10-15-qwen35-4b-small-model-profile-dev.json |
| 2026-10-15 | final4-default-holdout | Qwen3.5-4B-Q8_0.gguf | small-model profile | ff599ba7b1+wip | 2 | 29 | 84.5% [73.1, 91.6] | – | 84.5% | 2.5 | 2026-10-15-qwen35-4b-small-model-profile-holdout.json |
| 2026-10-15 | after-qwen35-4b | Qwen3.5-4B-Q8_0.gguf | small-model profile | a24ed13598 | 3 | 111 | 89.8% [86.1, 92.6] | 90.7% | 87.4% | 3.0 | 2026-10-15-qwen35-4b-after.json |
| 2026-10-15 | qwen35-9b | Qwen3.5-9B-Q5_K_M.gguf | small-model profile | a24ed13598 | 3 | 111 | 95.8% [93.1, 97.5] | 96.3% | 94.3% | 2.5 | 2026-10-15-qwen35-9b-after.json |
| 2026-10-15 | v2-qwen35-4b | Qwen3.5-4B-Q8_0.gguf | small-model profile | 6d3e804 | 3 | 111 | 95.2% [92.3, 97.0] | 95.1% | 95.4% | 3.5 | 2026-10-16-qwen35-4b-v2.json |
| 2026-10-15 | v3-qwen35-4b-rules | Qwen3.5-4B-Q8_0.gguf | small-model profile, no thinking | 0e5caa7 | 3 | 111 | 95.2% [92.3, 97.0] | 95.5% | 94.3% | 3.0 | 2026-10-16-qwen35-4b-v3-rules.json |
| 2026-10-16 | v3-qwen35-4b-think-512 | Qwen3.5-4B-Q8_0.gguf | profile + thinking ≤512 | 0e5caa7 | 3 | 111 | 98.2% [96.1, 99.2] | 98.8% | 96.6% | 7.0 | 2026-10-16-qwen35-4b-v3-think-512.json |
| 2026-10-16 | v3-qwen35-4b-think | Qwen3.5-4B-Q8_0.gguf | profile + thinking, no limit | 0e5caa7 | 3 | 111 | 98.5% [96.5, 99.4] | 98.8% | 97.7% | 7.0 | 2026-10-16-qwen35-4b-v3-think.json |
| 2026-10-16 | v2world-qwen35-4b-think512 | Qwen3.5-4B-Q8_0.gguf | v2 suite · thinking ≤512 | 0e5caa7 | 3 | 84 | 66.3% [60.2, 71.8] | 63.5% | 74.6% | 15.6 | 2026-10-16-v2-qwen35-4b-think512.json |
| 2026-10-16 | v2world-qwen35-4b-nothink | Qwen3.5-4B-Q8_0.gguf | v2 suite · no thinking | 0e5caa7 | 3 | 84 | 57.9% [51.8, 63.9] | 55.6% | 65.1% | 6.0 | 2026-10-16-v2-qwen35-4b-nothink.json |
| 2026-10-16 | v2world-qwen35-9b-think512 | Qwen3.5-9B-Q5_K_M.gguf | v2 suite · thinking ≤512 | 0e5caa7 | 3 | 84 | 72.2% [66.4, 77.4] | 67.7% | 85.7% | 12.1 | 2026-10-16-v2-qwen35-9b-think512.json |
| 2026-10-19 | nemotron3-nano-4b-think512 | NVIDIA-Nemotron-3-Nano-4B-Q8_0.gguf | profile + thinking ≤512 | 0e5caa7 | 3 | 111 | 79.0% [74.3, 83.0] | 79.3% | 78.2% | 5.0 | 2026-10-19-nemotron3-nano-4b-think512.json |
| 2026-10-19 | gemma4-e4b-think512 | gemma-4-E4B-it-Q8_0.gguf | profile + thinking ≤512 | 0e5caa7 | 3 | 111 | 94.9% [92.0, 96.8] | 94.7% | 95.4% | 6.0 | 2026-10-19-gemma4-e4b-think512.json |
| 2026-10-19 | qwen38-4b-distill-think512 | Qwen3.8-4B-Distill-Q8_0.gguf | profile + thinking ≤512 | 0e5caa7 | 3 | 111 | 92.5% [89.2, 94.9] | 92.3% | 93.1% | 5.5 | 2026-10-19-qwen38-4b-distill-think512.json |
| 2026-10-19 | v2world-qwen38-4b-distill-think512 | Qwen3.8-4B-Distill-Q8_0.gguf | v2 suite · thinking ≤512 | 0e5caa7 | 3 | 84 | 54.4% [48.2, 60.4] | 54.0% | 55.6% | 9.3 | 2026-10-19-v2-qwen38-4b-distill-think512.json |
| 2026-10-19 | v2world-gemma4-e4b-think512 | gemma-4-E4B-it-Q8_0.gguf | v2 suite · thinking ≤512 | 0e5caa7 | 3 | 84 | 62.7% [56.6, 68.4] | 60.3% | 69.8% | 8.5 | 2026-10-19-v2-gemma4-e4b-think512.json |
| 2026-10-28 | lfm3-1.7b-think512 | LFM3-1.7B-Q8_0.gguf | think-512 | 0e5caa7 | 3 | 111 | 90.1% [86.4, 92.9] | 91.1% | 87.4% | 11.5 | 20261028-162358-lfm3-1.7b-think512.json |
| 2026-10-28 | v2world-lfm3-1.7b-think512 | LFM3-1.7B-Q8_0.gguf | think-512 | 0e5caa7 | 3 | 84 | 57.9% [51.8, 63.9] | 56.6% | 61.9% | 36.6 | 20261028-181232-v2world-lfm3-1.7b-think512.json |
| 2026-11-29 | v3-bonsai25-27b-ptq1-pass1 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | baseline | 7e098969c9 | 1 | 51 | 96.1% [86.8, 98.9] | 94.7% | 100.0% | 17.6 | 20261129-161500-v3-bonsai25-27b-ptq1-pass1.json |
| 2026-11-30 | v3-bonsai25-27b-64k | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | baseline | 7e098969c9 | 1 | 51 | 96.1% [86.8, 98.9] | 97.4% | 92.3% | 16.1 | 20261130-095314-v3-bonsai25-27b-64k.json |
| 2026-11-30 | v3-qwen35-4b-32k-control | Qwen3.5-4B-Q8_0.gguf | baseline | 7e098969c9 | 3 | 51 | 87.6% [81.4, 91.9] | 93.0% | 71.8% | 20.1 | 20261130-102516-v3-qwen35-4b-32k-control.json |
| 2026-11-30 | v3-qwen35-4b-64k | Qwen3.5-4B-Q8_0.gguf | baseline | 7e098969c9 | 3 | 51 | 83.7% [77.0, 88.7] | 88.6% | 69.2% | 15.1 | 20261130-104348-v3-qwen35-4b-64k.json |
| 2026-11-30 | v3-qwen35-4b-64k-f16 | Qwen3.5-4B-Q8_0.gguf | baseline | 7e098969c9 | 3 | 51 | 85.6% [79.2, 90.3] | 92.1% | 66.7% | 48.4 | 20261130-113918-v3-qwen35-4b-64k-f16.json |
| 2026-11-30 | v3-bonsai25-27b-64k-no-prefetch | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | no-prefetch | 7e098969c9 | 1 | 51 | 92.2% [81.5, 96.9] | 94.7% | 84.6% | 19.6 | 20261130-120000-v3-bonsai25-27b-64k-no-prefetch.json |
| 2026-11-30 | v3-bonsai25-27b-64k-prefetch-app | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 51 | 96.1% [86.8, 98.9] | 97.4% | 92.3% | 16.1 | 20261130-121931-v3-bonsai25-27b-64k-prefetch-app.json |
| 2026-12-01 | v4-bonsai25-27b-r1 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 51 | 90.2% [79.0, 95.7] | 90.5% | 88.9% | 34.2 | 20261201-010150-v4-bonsai25-27b-r1.json |
| 2026-12-01 | v4-bonsai25-27b-r2 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 51 | 94.1% [84.1, 98.0] | 95.2% | 88.9% | 33.3 | 20261201-014906-v4-bonsai25-27b-r2.json |
| 2026-12-01 | v5-bonsai25-27b-r1 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 48 | 77.1% [63.5, 86.7] | 81.6% | 60.0% | 48.9 | 20261201-024729-v5-bonsai25-27b-r1.json |
| 2026-12-01 | v5-bonsai25-27b-r2 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 48 | 83.3% [70.4, 91.3] | 84.2% | 80.0% | 45.1 | 20261201-034734-v5-bonsai25-27b-r2.json |
| 2026-12-01 | v5-bonsai25-27b-r3 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 48 | 81.2% [68.1, 89.8] | 84.2% | 70.0% | 49.6 | 20261201-044155-v5-bonsai25-27b-r3.json |
| 2026-12-01 | v5-bonsai25-27b-r4 | Ternary-Bonsai-2.5-27B-PTQ1_0.gguf | prefetch-app | 7e098969c9 | 1 | 48 | 81.2% [68.1, 89.8] | 81.6% | 80.0% | 43.3 | 20261201-053920-v5-bonsai25-27b-r4.json |
| 2026-12-01 | v5-bonsai25-27b-mtp-q8 | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 48 | 85.4% [72.8, 92.8] | 86.8% | 80.0% | 16.3 | 20261201-073144-v5-bonsai25-27b-mtp-q8.json |
| 2026-12-01 | v6-bonsai25-27b-r1 | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 42 | 81.0% [66.7, 90.0] | 84.4% | 70.0% | 16.6 | 20261201-080554-v6-bonsai25-27b-r1.json |
| 2026-12-01 | v6-bonsai25-27b-r2 | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 42 | 78.6% [64.1, 88.3] | 81.2% | 70.0% | 17.8 | 20261201-084037-v6-bonsai25-27b-r2.json |
| 2026-12-01 | v6-bonsai25-27b-lean | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 42 | 73.8% [58.9, 84.7] | 78.1% | 60.0% | 13.8 | 20261201-090029-v6-bonsai25-27b-lean.json |
| 2026-12-01 | v6-bonsai25-27b-lean2 | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 42 | 78.6% [64.1, 88.3] | 81.2% | 70.0% | 19.4 | 20261201-093136-v6-bonsai25-27b-lean2.json |
| 2026-12-01 | v6-bonsai25-27b-lean3 | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 42 | 81.0% [66.7, 90.0] | 84.4% | 70.0% | 18.3 | 20261201-095950-v6-bonsai25-27b-lean3.json |
| 2026-12-01 | v3-bonsai25-27b-lean | Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf | prefetch-app | 7e098969c9 | 1 | 51 | 94.1% [84.1, 98.0] | 94.7% | 92.3% | 9.1 | 20261201-100951-v3-bonsai25-27b-lean.json |
