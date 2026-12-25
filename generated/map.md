| Window | Start | Last byte | KiB | Type |
|---|---|---|---:|---|
| BOOT | 00000000 | 00003FFF | 16 | rom |
| SRAM | 00100000 | 00107FFF | 32 | sram |
| TEXT | 00200000 | 00200FFF | 4 | mmio |
| VCTL | 00201000 | 00201FFF | 4 | mmio |
| KEYS | 00300000 | 00300FFF | 4 | mmio |
| GPIO | 00400000 | 00400FFF | 4 | mmio |
| GFX | 00500000 | 00500FFF | 4 | mmio |
| AUDIO | 00600000 | 00600FFF | 4 | mmio |
| QSPI | 00700000 | 00700FFF | 4 | mmio |
| UART | 00800000 | 00800FFF | 4 | mmio |
| MEMCTL | 00801000 | 00801FFF | 4 | mmio |
| DMA | 00802000 | 00802FFF | 4 | mmio |
| TIMER | 00803000 | 00803FFF | 4 | mmio |
| CODE | 80000000 | 801FFFFF | 2048 | rx |
| DATA | 80200000 | 803EFFFF | 1984 | rw |
| STACK | 803F0000 | 803FFFFF | 64 | rw |
| RAMFS | 80400000 | 8040FFFF | 64 | rw |
| HEAP | 80410000 | 807FFFFF | 4032 | rw |
| FB0 | 80800000 | 808FFFFF | 1024 | dma |
| FB1 | 80900000 | 809FFFFF | 1024 | dma |
| ASSETS | 80A00000 | 80FFFFFF | 6144 | dma |
| RESERVED | 81000000 | 87FFFFFF | 114688 | reserved |
