# defenders-0002: a wave whose defender count the placement raises above the load's pool block

- **Date:** 2026-12-31. **Host:** Wine 11.0 old WoW64 with the ExtractIcon patch (`oracle/env.sh` default), Xvfb 1024x768x24 on display `:281` (`ORACLE_ID=171`), a null sink of its own, INI `Size=1 PlayMode=1 StratAsk=0`, directories of one or two one-icon fixture programs. [ORACLE defenders-0002]
- **Prefix:** a copy of the registered prefix, removed afterwards. [ORACLE defenders-0002]
- **Bulk (gitignored):** `work/oracle/m5close-nodef-1` … `-9` and `-11` … `-20`; the scripts are in `work/world/m5close/oracle-nodef/`. 19 runs of the program. [ORACLE defenders-0002]
- **How the state is told:** the limit of the pool-2 selector is 0x7f when the load made a block of one record and 0x37f for one unit. DGROUP:0x932e does not tell it, since the placement's rewrite stores its result there. [ORACLE defenders-0002]

## 1. A load without defenders, natural
- With `Complex=0` and one icon, three waves whose load made a one-record block and whose count DGROUP:0x92f0 the placement set to 8 each ended in a page fault on the first wave frame: run 2 (wave 6), run 4 (wave 6), run 9 (wave 2 of a new game). [ORACLE defenders-0002]
- The fault is `page fault on read access to 0xffffffff` at 0347:20f6, the recount's read in seg7:0x2080, with BX = 0x380 (record 7) and the pool-2 selector as ES, called from the launch seg8:0x9464. [ORACLE defenders-0002]
- In the two runs whose times were taken, the process is gone 240 … 270 ms after the state becomes 1. No defender is seen and no dialog appears (the harness switches Wine's crash dialog off). [ORACLE defenders-0002]
- The one record holds `state` 1 and non-zero words of an earlier wave in runs 2 and 4, and is all zero in run 9. [ORACLE defenders-0002]
- The recount ends every launch pass, so the fault needs no defender to be launched. [ORACLE defenders-0002]
- **Control:** waves with a one-record block and a count of 0, and waves with a 0x37f block and a count of 8, were played to the gate without a fault. [ORACLE defenders-0002]

## 2. Other raises
- **One unit raised to two,** natural, `Complex=1` (run 16, wave 2): the count goes from 8 to 16 over a block with limit 0x37f, and the recount faults at 0347:20f6 with BX = 0x700 (record 15). Seen once. [ORACLE defenders-0002]
- **Forced** (DGROUP:0x932e and 0x92f0 written in the briefing): with one icon, count 8, the same fault at 0347:20f6 (run 11); with two icons, count 8, a fault in the launch at 034f:94a3 reading record 1, icon 1's (runs 12 and 19); with one icon, `Complex=1`, count 16, the launch faults there reading record 8 (run 20). [ORACLE defenders-0002]

## Not checked
- Real Windows or Windows 3.1: the read faults by the selector limit that Wine gives the block. [OPEN]
- A natural wave with two icons, a repeat of the natural raise of one unit to two, `Complex` 2 and higher, a restored game. [OPEN]

## Cleanup
- The prefix is removed. [ORACLE defenders-0002]
