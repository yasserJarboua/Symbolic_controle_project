| engine | N | symbolic states | T_abs | T_ctrl | T_abs + T_ctrl | iterations | peak memory (process) | controllable | closed-loop range (sim) |
|---|---|---|---|---|---|---|---|---|---|
| explicit | 3 | 10^3 | 1.6 ms | 239 us | 1.8 ms | 1 | 30 MB (interpreter baseline 30 MB) | 100 % | - |
| explicit | 4 | 10^4 | 7.1 ms | 1.4 ms | 8.5 ms | 1 | 33 MB (interpreter baseline 29 MB) | 100 % | - |
| explicit | 5 | 10^5 | 143.2 ms | 10.4 ms | 153.6 ms | 1 | 67 MB (interpreter baseline 29 MB) | 100 % | - |
| explicit | 6 | 10^6 | 1.66 s | 113.1 ms | 1.77 s | 1 | 476 MB (interpreter baseline 30 MB) | 100 % | - |
| explicit | 7 | 10^7 | 19.61 s | 1.38 s | 20.99 s | 1 | 1365 MB (interpreter baseline 29 MB) | 100 % | - |
| factored | 3 | 10^3 | 304 us | 35 us | 340 us | 1 | 30 MB (interpreter baseline 30 MB) | 100 % | [17.000, 22.000] |
| factored | 4 | 10^4 | 333 us | 38 us | 371 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 5 | 10^5 | 324 us | 40 us | 364 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 6 | 10^6 | 322 us | 37 us | 359 us | 1 | 30 MB (interpreter baseline 30 MB) | 100 % | [17.000, 22.000] |
| factored | 7 | 10^7 | 370 us | 50 us | 420 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 8 | 10^8 | 335 us | 43 us | 378 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 10 | 10^10 | 383 us | 57 us | 440 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 20 | 10^20 | 319 us | 36 us | 355 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 100 | 10^100 | 420 us | 49 us | 469 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 10000 | 10^10000 | 309 us | 35 us | 345 us | 1 | 30 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
| factored | 1000000 | 10^1000000 | 326 us | 37 us | 364 us | 1 | 32 MB (interpreter baseline 29 MB) | 100 % | [17.000, 22.000] |
