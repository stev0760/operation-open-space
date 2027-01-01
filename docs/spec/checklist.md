# Feature checklist

The master ledger of what the port reproduces from Operation: Inner Space v1.29.08. Progress is the status columns of this file and nothing else. Only the orchestrator edits it. [DESIGN]

## Columns
| Column | Content |
|---|---|
| ID | `AREA-nn`, stable: never renumbered or reused [DESIGN] |
| Feature | One behaviour, in the original's own words where it has them |
| Evidence | The tags that establish the feature |
| Spec, RE, Port, Edition | Statuses from the vocabularies below. A new row starts at RE `none` and Port `todo` [DESIGN] |

## Evidence
- A MANUAL tag names a topic of the 2000 help file. Three Ship Factory topics exist only in the 1998 file: Customizing Ships, Editing Ship Bitmaps and Sharing Custom Ships With Others.
- A STRING tag names an ENG_LANG.DLL string-table block, as [resources](../re/resources.md) defines it. The `id n` after the tag gives the string id.
- Other resource tags name a type and an id. DGROUP and segN tags give the address of a key name or a text string.
- [OPEN] inside a feature marks the open part of that row.

## Vocabularies
Spec names the strongest source, in the order of its rows below. [DESIGN]

| Column | Value | Meaning |
|---|---|---|
| Spec | `specified` | A file under `docs/spec/` specifies the feature |
| Spec | `oracle` | An oracle digest records it in the running original |
| Spec | `manual` | A help topic describes it |
| Spec | `code` | Only the original's code shows it, as a `docs/re/` file describes |
| Spec | `strings` | Only resource or data-segment strings name it |
| RE | `none` | No address yet |
| RE | `located` | A `docs/re/` file gives its address |
| RE | `understood` | `docs/re/` explains the code path |
| RE | `verified` | An independent verifier confirmed it |
| Port | `todo` | Not started |
| Port | `wip` | In progress |
| Port | `done` | Implemented |
| Port | `verified` | Matches the oracle |
| Edition | `demo` | The unregistered build has it: an oracle run saw it, or the demo's own text offers it |
| Edition | `registered` | Full version only, per the Why Register Inner Space?, Ordering Instructions or Ship Factory topics, or a refusal the demo shows |
| Edition | `unknown` | Not yet established |

## KEY: Key bindings and mouse

One row per binding. MAINACCEL and FACTACCEL are the accelerator tables in ENG_LANG.DLL. The in-game key list is strings 1200–1258, and strings 1300–1340 give its meanings.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| KEY-01 | Up Arrow: thrust | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1223 [ORACLE runtime-0001] | oracle | none | done | demo |
| KEY-02 | Ctrl+Up Arrow: OverThruster (turbo thrust) | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1224 | manual | none | done | unknown |
| KEY-03 | Left/Right Arrow: turn | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1226 | manual | none | done | unknown |
| KEY-04 | Shift or Space: fire gun | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1227 [BYTES seg11:0x4db0 seg11:0x4ddc seg11:0x4de8 seg7:0x87a] [ORACLE core-0002] | oracle | verified | verified | unknown |
| KEY-05 | Down Arrow: brake | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1225 | manual | none | done | unknown |
| KEY-06 | Z/Return: fire the weapon system on key release (WILDCARD DEFENSE fires on key press); Action mode only | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 77] id 1228 [BYTES seg11:0x6e11 seg11:0x6f74 seg11:0x6f58 seg11:0xac86] [ORACLE wave-0001] [ORACLE core-0002] | oracle | verified | done | unknown |
| KEY-07 | H: call the ambulance | [MANUAL QuickStart] [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 77] id 1229 [BYTES seg11:0x6e8e seg11:0x6fb0 seg11:0x6fcc seg16:0xb4e] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | done | unknown |
| KEY-08 | F1: online help (MAINACCEL command 240) | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 76] id 1207 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg2:0x164b] | manual | located | wip | unknown |
| KEY-09 | F2: online help (MAINACCEL command 256) | [BYTES ENG_LANG.DLL STRING 76] id 1207 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg2:0x1652] | strings | located | done | unknown |
| KEY-10 | T: next target (any type); shows targeting instead of a message | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1200 [BYTES seg11:0x7215 seg11:0x7233] | manual | verified | done | unknown |
| KEY-11 | R: ship target ("Smart Target") | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1201 [BYTES ENG_LANG.DLL STRING 82] id 1301 [BYTES seg11:0x7215 seg11:0x7233] | manual | verified | done | unknown |
| KEY-12 | I: icon target | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1203 [BYTES seg11:0x7215 seg11:0x7233] | manual | verified | done | unknown |
| KEY-13 | V: virus target | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1204 | manual | none | done | unknown |
| KEY-14 | Y: hazard target | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1202 | manual | none | done | unknown |
| KEY-15 | U: defender target | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1205 | manual | none | done | unknown |
| KEY-16 | Ctrl + a targeting key: target the closest object of that type | [MANUAL General] | manual | none | done | unknown |
| KEY-17 | M: show the most recent message | [MANUAL General] [BYTES ENG_LANG.DLL STRING 76] id 1206 | manual | none | wip | unknown |
| KEY-18 | Tab: change the current weapon | [MANUAL General] [BYTES ENG_LANG.DLL STRING 77] id 1230 [BYTES seg11:0xadf0 seg11:0xae94] [ORACLE wave-0001] [ORACLE core-0002] | oracle | verified | done | unknown |
| KEY-19 | CapsLock: cloak or shield on/off; the shield's step +0x10 runs 1 → 7 with one 0x05 per toggle, and the sprite takes ISPACE.DLL ordinal 17's two transition cells, then the ball | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 77] id 1231 [BYTES seg11:0x4c72] [BYTES seg11:0x4b97 seg10:0x7328] [BYTES ISPACE.DLL seg6:0x5538] [ORACLE core-0005] | oracle | verified | done | demo |
| KEY-20 | P: perspective shift to a teammate and back | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 76] id 1215 [BYTES seg11:0xaece] | manual | verified | done | unknown |
| KEY-21 | B: show the game speed on the target display | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 76] id 1208 [BYTES seg11:0x71d4] | manual | located | done | unknown |
| KEY-22 | Alt+Plus / Alt+Minus (also Alt+=, Alt+-): game speed up/down (commands 401/411) | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 77] id 1221 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg10:0x7e1c] | manual | understood | done | unknown |
| KEY-23 | Ctrl+Plus / Ctrl+Minus: rescale the game (1/2x, 1x, 2x) | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 77] id 1220 [BYTES seg10:0x9a2a] [BYTES seg6:0xb07] [ORACLE core-0011] | manual | understood | done | unknown |
| KEY-24 | Plus / Minus: radar zoom | [BYTES ENG_LANG.DLL STRING 77] id 1219 [BYTES ENG_LANG.DLL STRING 83] id 1319 [MANUAL General] [BYTES seg11:0x7215] [BYTES seg11:0x772e seg11:0x719c] | strings | verified | done | unknown |
| KEY-25 | F12: toggle Action and Strategy modes | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 77] id 1222 [BYTES seg11:0x6d19] [BYTES seg11:0x6d6c] [ORACLE strategy-0001] | oracle | verified | verified | unknown |
| KEY-26 | Alt+G: Game Settings dialog (command 192) | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 76] id 1209 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg10:0x7f18] | manual | understood | done | unknown |
| KEY-27 | Alt+I: open/close the Icon Watch (command 491) | [MANUAL Icons] [BYTES ENG_LANG.DLL STRING 76] id 1210 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg11:0x6e94] [BYTES seg2:0x4f0] | manual | understood | verified | unknown |
| KEY-28 | Alt+R: Ship Watch (command 471) | [BYTES ENG_LANG.DLL STRING 76] id 1211 [BYTES ENG_LANG.DLL STRING 82] id 1311 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg11:0x6ea0] | code | understood | todo | unknown |
| KEY-29 | Alt+B: Boss Key (command 412) | [BYTES ENG_LANG.DLL STRING 76] id 1212 [BYTES ENG_LANG.DLL STRING 83] id 1312 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg2:0x1486] | code | understood | done | unknown |
| KEY-30 | Alt+X: exit the game (command 176) | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 76] id 1213 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [ORACLE smoke-0001] [BYTES seg2:0x1625] [BYTES seg2:0xe07] [BYTES seg2:0x14ea seg2:0xd78] | oracle | verified | done | demo |
| KEY-31 | Alt+S: save the game (command 422) | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 76] id 1214 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES ENG_LANG.DLL STRING 146] id 2324 [BYTES seg10:0x8568] [BYTES seg2:0x166c seg2:0x15b7 seg10:0x8568] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | verified | registered |
| KEY-32 | Alt+X then S: save on exit | [MANUAL High Scores] [BYTES ENG_LANG.DLL DIALOG 244] [BYTES seg2:0xe50 seg10:0x8568 seg6:0x99b6] [ORACLE core-0003] | oracle | verified | done | registered |
| KEY-33 | Ctrl+Alt+X: self destruct | [BYTES ENG_LANG.DLL STRING 77] id 1216 [BYTES ENG_LANG.DLL STRING 83] id 1316 [BYTES seg11:0x6f3a] | strings | understood | done | unknown |
| KEY-34 | ESC while playing: abort to the intro, offering a save | [MANUAL High Scores] [BYTES seg2:0x55c seg10:0x8568] | manual | verified | verified | unknown |
| KEY-35 | ESC on a test track, after the gun: the race ends; a second ESC asks for the exit | [MANUAL Race Courses] [BYTES seg11:0x6b72-0x6c31] [ORACLE race-0002] | oracle | verified | done | unknown |
| KEY-36 | ESC in the black hole: return to Inner Space | [MANUAL Inner Demon] | manual | none | todo | registered |
| KEY-37 | ESC on the title or intro: skip it; opens Restore Game, or Navigation after the desk scene | [MANUAL QuickStart] [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 77] id 1217 [ORACLE smoke-0001] [ORACLE newgame-0001] | oracle | none | done | demo |
| KEY-38 | ESC in the pre-wave briefing: skip it and start the wave | [MANUAL Game Settings] [ORACLE runtime-0001] [BYTES seg7:0x2cc] | oracle | understood | done | demo |
| KEY-39 | Space in the intro or briefing: skip a minor section | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 77] id 1218 | manual | none | done | unknown |
| KEY-40 | Ctrl held on entering the ambulance or Hall of Justice: skip the landing; the fast flag DGROUP:0x928 is set in the poll of the change to state 6 and cleared with phase 64, and only the descent changes (the jet is skipped, the ship steps 4 px) | [MANUAL Game Settings] [BYTES seg15:0x3914 seg16:0x1e6e] [ORACLE core-0007] | oracle | verified | done | unknown |
| KEY-41 | S during the intro: start a new demo and choose its ship | [MANUAL QuickStart] | manual | none | wip | unknown |
| KEY-42 | C during the intro: continue the most recent demo | [MANUAL QuickStart] | manual | none | wip | unknown |
| KEY-43 | ESC during the demo: stop it and return to the intro | [MANUAL QuickStart] | manual | none | todo | unknown |
| KEY-44 | R on the title screen: order the full game | [BYTES ENG_LANG.DLL STRING 145] id 2310 [BYTES ENG_LANG.DLL DIALOG 799] [ORACLE smoke-0001] | oracle | none | done | demo |
| KEY-45 | W: open the Ship Watch; each press watches another ship | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1237 [BYTES seg11:0x7127] [BYTES seg13:0x563c] | manual | verified | done | unknown |
| KEY-46 | Ctrl+W: open the Ship Watch, or close it when open | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1246 [BYTES seg13:0x563c] | manual | verified | done | unknown |
| KEY-47 | Alt+W: watch one of your defenders (command 481) | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 79] id 1255 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg13:0x563c] | manual | verified | done | unknown |
| KEY-48 | Ctrl+A: ask ships to attack my target | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1242 [BYTES seg13:0x8570] | manual | verified | done | unknown |
| KEY-49 | Ctrl+D: ask ships to defend my target | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1243 [BYTES seg13:0x8e98] | manual | verified | done | unknown |
| KEY-50 | Ctrl+H: ask ships to help me | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 79] id 1248 [BYTES seg11:0x6f84] [BYTES seg13:0x81c2] | manual | verified | done | unknown |
| KEY-51 | Ctrl+F: challenge the targeted ship to a fight | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 79] id 1249 [BYTES seg13:0x915c] | manual | verified | done | unknown |
| KEY-52 | Ctrl+E: ask ships to exit the wave | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1247 [BYTES seg13:0x9f3e] | manual | verified | done | unknown |
| KEY-53 | Ctrl+S: ask ships to self-preserve | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1245 [BYTES seg13:0x9810] | manual | verified | done | unknown |
| KEY-54 | Ctrl+C: ask ships to capture my target | [BYTES ENG_LANG.DLL STRING 78] id 1241 [BYTES ENG_LANG.DLL STRING 84] id 1332 [MANUAL Dealing With Other Ships] [BYTES seg13:0x9ce0] | strings | verified | done | unknown |
| KEY-55 | Ctrl+G: ask ships to get a gas tank | [BYTES ENG_LANG.DLL STRING 78] id 1244 [BYTES ENG_LANG.DLL STRING 84] id 1335 [BYTES seg13:0xa01c] | strings | verified | done | unknown |
| KEY-56 | Strategy mode C: capture my target; the manual's Q is remapped to H and calls the ambulance | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1232 [BYTES seg13:0xa234] [BYTES seg11:0xb306] [ORACLE strategy-0001] | oracle | verified | done | unknown |
| KEY-57 | Strategy mode A: attack my target | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1233 [BYTES seg13:0xa186] | manual | understood | done | unknown |
| KEY-58 | Strategy mode D: defend my target | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1234 [BYTES seg13:0xa4f4] | manual | understood | done | unknown |
| KEY-59 | Strategy mode G: refuel (get gas) | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1235 [BYTES seg13:0xa47c] | manual | understood | done | unknown |
| KEY-60 | Strategy mode S: self-preserve | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1236 [BYTES seg13:0xa568] | manual | understood | done | unknown |
| KEY-61 | Strategy mode E: exit the wave | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 78] id 1238 [BYTES seg13:0xa3c8] | manual | understood | done | unknown |
| KEY-62 | H, "help me" in the key list: the ambulance call, the same in Action and Strategy modes | [BYTES ENG_LANG.DLL STRING 78] id 1239 [BYTES ENG_LANG.DLL STRING 84] id 1339 [BYTES seg16:0xb4e] [ORACLE strategy-0001] | oracle | verified | done | unknown |
| KEY-63 | Alt+A: defenders attack my target (command 441) | [MANUAL Icons] [BYTES ENG_LANG.DLL STRING 79] id 1251 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg13:0x9a18] | manual | verified | done | unknown |
| KEY-64 | Alt+D: defenders defend my target; MAINACCEL has no Alt+D entry [OPEN] | [MANUAL Icons] [BYTES ENG_LANG.DLL STRING 79] id 1252 [BYTES seg13:0xa4f4] | manual | understood | done | unknown |
| KEY-65 | Alt+E: defenders exit the wave (command 461) | [MANUAL Icons] [BYTES ENG_LANG.DLL STRING 79] id 1256 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg11:0x70bb] | manual | verified | done | unknown |
| KEY-66 | Alt+H: defenders return and defend me (command 451) | [MANUAL Icons] [BYTES ENG_LANG.DLL STRING 79] id 1257 [BYTES ENG_LANG.DLL ACCELERATOR MAINACCEL] [BYTES seg11:0x6f94] [BYTES seg13:0x9ae8] | manual | verified | done | unknown |
| KEY-67 | Double-click mid-screen: toggle full screen and window | [MANUAL General] [BYTES INSTALL.EXE DIALOG 1774] [BYTES seg2:0x1152] | manual | understood | done | unknown |
| KEY-68 | Double-click the score / target / radar / damage / weapon display: matching help page | [MANUAL General] [MANUAL High Scores] | manual | none | todo | unknown |
| KEY-69 | Double-click a score in the score list: that game's description | [MANUAL High Scores] | manual | none | todo | unknown |
| KEY-70 | Joystick: 2-axis steering; button 1 fires the gun, button 2 a weapon by default | [MANUAL Joystick Settings] | manual | none | wip | unknown |
| KEY-71 | Factory Alt+G: options (command 192) | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] | strings | none | todo | registered |
| KEY-72 | Factory Alt+X: exit (command 176) | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] | strings | none | todo | registered |
| KEY-73 | Factory Alt+S: throw a rock at the ship to play its hit sound (command 191) | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] | manual | none | todo | registered |
| KEY-74 | Factory Alt+A (command 131); matches the N&AME: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2291 | strings | none | todo | registered |
| KEY-75 | Factory Alt+R (command 141); matches the C&REATOR: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2292 | strings | none | todo | registered |
| KEY-76 | Factory Alt+B (command 151); matches the &BODY: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 143] id 2283 | strings | none | todo | registered |
| KEY-77 | Factory Alt+P (command 171); matches the &PAINT: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2295 | strings | none | todo | registered |
| KEY-78 | Factory Alt+T (command 231); matches the &TRIM: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2296 | strings | none | todo | registered |
| KEY-79 | Factory Alt+U (command 181); matches the THR&UST: label [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2298 | strings | none | todo | registered |
| KEY-80 | Factory Alt+N (command 240); matches the &New button [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2301 | strings | none | todo | registered |
| KEY-81 | Factory Alt+D (command 245); matches the &Delete button [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2302 | strings | none | todo | registered |
| KEY-82 | Factory Alt+H (command 210); matches the &Handling.. button [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 144] id 2303 | strings | none | todo | registered |
| KEY-83 | Factory Alt+V (command 220); matches the Beha&vior.. button [OPEN] | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] [BYTES ENG_LANG.DLL STRING 145] id 2304 | strings | none | todo | registered |
| KEY-84 | Factory Tab / Shift+Tab (commands 500/510) | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] | strings | none | todo | registered |
| KEY-85 | Factory F1 (command 256) | [BYTES ENG_LANG.DLL ACCELERATOR FACTACCEL] | strings | none | todo | registered |
| KEY-86 | Cheat keys: DELETE toggles them; while on, 1 to 9 and F3 to F9 call in ships, add fuel, resources and weapons, force a crime, toggle god mode and stop the defender launches | [BYTES seg11:0x6ee7] [BYTES seg11:0x72e0] [ORACLE ships-0003] | oracle | verified | done | registered |

## WIN: Windows, dialogs and panels

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| WIN-01 | Main window: class `Inner Space`, WS_POPUP full screen by default; title "Limited Inner Space" in the demo | [MANUAL General] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 147] id 2338 [BYTES seg6:0x12b6] [BYTES seg6:0x146f] | oracle | understood | done | demo |
| WIN-02 | Resizable windowed mode | [MANUAL General] [BYTES INSTALL.EXE DIALOG 1774] [BYTES seg2:0x3eb] [BYTES seg6:0x146a] | manual | understood | done | unknown |
| WIN-03 | Title screen: OPERATION:, edition and version line, copyright, demo-day line, Press 'R', "ESC to play - Alt-X to Exit" | [ORACLE smoke-0001] [ORACLE depth8-0001] [ORACLE intro-0001] [BYTES ENG_LANG.DLL STRING 133] id 2121 [BYTES ENG_LANG.DLL STRING 159] id 2542 [BYTES seg15:0x5809] [ORACLE install-0001] [ORACLE m2-accept-0001] | oracle | verified | done | demo |
| WIN-04 | Title-screen hint "For best results, change Windows to 256 color mode" above 8 bpp | [ORACLE depth8-0001] [BYTES DGROUP:0x129d] [BYTES seg6:0x1716] | oracle | understood | todo | demo |
| WIN-05 | Paused state: title "Inner Space - PAUSED..", PAUSED, CLICK HERE TO PLAY | [ORACLE smoke-0001] [BYTES ENG_LANG.DLL STRING 128] id 2044 [BYTES ENG_LANG.DLL STRING 127] id 2028 [BYTES ENG_LANG.DLL STRING 127] id 2027 [BYTES seg2:0x9c4] | oracle | located | todo | demo |
| WIN-06 | Status display: score, target, radar, damage, play time, current weapon | [MANUAL General] [ORACLE runtime-0001] [BYTES seg11:0xafe] [BYTES seg11:0xc5d seg11:0xc97 seg11:0xcf6 seg11:0xcf9] [BYTES seg11:0x2120 seg11:0x3e48 seg2:0x970] | oracle | verified | done | demo |
| WIN-07 | Score readout, lower left of the status display | [MANUAL High Scores] [BYTES seg11:0x4ea] [BYTES seg11:0x11f4 seg11:0x1202] [BYTES seg11:0x1bda seg11:0x4b8] | manual | verified | verified | unknown |
| WIN-08 | Target display: direction arrow, team and attitude in blue/grey/red, starfield at High or Highest detail; CURRENT TARGET (AUTO/MANUAL) | [MANUAL General] [ORACLE runtime-0001] [BYTES ENG_LANG.DLL STRING 59] id 931 [BYTES ENG_LANG.DLL STRING 59] id 932 [BYTES seg13:0x24aa seg3:0xf4 seg3:0x0 seg3:0x1542] [ORACLE wave-0001] | oracle | located | done | demo |
| WIN-09 | Messages in the target display, shown for a few seconds | [MANUAL General] [BYTES seg3:0x6ec seg3:0x6fa seg3:0x7c6 seg3:0x813 seg10:0xa332 seg3:0x14d6] [ORACLE wave-0001] | oracle | verified | done | unknown |
| WIN-10 | Radar screen: colour coding, cloaked ships shown, zoom | [MANUAL General] [BYTES seg11:0x375f] [BYTES seg11:0x37 seg11:0x43 seg11:0xb0c seg11:0xb14 seg11:0x1b seg11:0x22] | manual | verified | done | unknown |
| WIN-11 | Damage display: Engine, Guns, Thruster, plus Wings or Cloak; green/amber/red/blinking red/grey | [MANUAL General] [BYTES ENG_LANG.DLL STRING 53] ids 840–844 [ORACLE wave-0001] [BYTES seg11:0x5fe] | oracle | verified | done | unknown |
| WIN-12 | Weapon display: WEAPON SYSTEM, missiles left | [MANUAL General] [ORACLE runtime-0001] [BYTES ENG_LANG.DLL STRING 59] id 934 [BYTES seg10:0x1fb2 seg11:0x2f8c seg11:0x2ff6 seg10:0x533a seg11:0x7c12 seg9:0x6963] [ORACLE probe-0001] [ORACLE core-0002] [ORACLE core-0006] | oracle | verified | verified | demo |
| WIN-13 | Play-time clock (wave clock) in the status display | [MANUAL General] [ORACLE runtime-0001] [BYTES seg11:0x1f0e] [BYTES seg11:0x1407 seg11:0x147d] [BYTES seg9:0x6689] [BYTES seg16:0x1f11] | oracle | verified | done | demo |
| WIN-14 | Game menu bar: menu 101 (Game, Ship Cmds, Defenders, Watch, Help) and menu 102 (adds Strategy), reloaded at each F12; whether the Strategy items act is [OPEN] | [MANUAL QuickStart] [MANUAL Display Options] [BYTES ENG_LANG.DLL MENU 101] [BYTES ENG_LANG.DLL MENU 102] [BYTES seg2:0x13b2] [BYTES seg11:0x6d19] [BYTES seg2:0x16a2] | manual | verified | done | unknown |
| WIN-15 | Popup menu: Options Menu, Game Options.., Exit Game | [BYTES ENG_LANG.DLL MENU POPUPMENU] [BYTES seg2:0x13b2] | strings | located | todo | unknown |
| WIN-16 | 3D game border | [MANUAL Display Options] [BYTES seg2:0xcb1] [BYTES seg2:0xca4 seg2:0xcb8 seg2:0xd54 seg2:0xd69 seg2:0xba4] | manual | verified | todo | unknown |
| WIN-17 | Logo intro: spinning SD_LOGO and "presents.. " | [ORACLE smoke-0001] [ORACLE depth8-0001] [ORACLE intro-0001] [BYTES ENG_LANG.DLL STRING 133] id 2118 [BYTES seg15:0x5809] | oracle | verified | done | demo |
| WIN-18 | Intro desk scene: the monitor types a weekday and time-of-day greeting with the pilot name, then the mission | [ORACLE newgame-0001] [BYTES ENG_LANG.DLL 5000 210] [BYTES ENG_LANG.DLL STRING 190] id 3032 [BYTES seg11:0x7aaa] [BYTES ISPACE.DLL seg8:0xa36] | oracle | verified | done | demo |
| WIN-19 | Launch: ship on a launch pad flies through a monitor; "PREPARE TO LAUNCH.. GOOD LUCK, (pilot)!"; the pad seg15:0x482e, the pad ship seg15:0x2a08 through ISPACE.DLL ordinal 12 with its flame and wing cuts, the 16 frames, the rise strip seg15:0x4c76 and the rise seg15:0x0 in states 0 and 6; the wing-repaired launch rebuilds the uncut square | [MANUAL General] [ORACLE runtime-0001] [BYTES ENG_LANG.DLL STRING 190] id 3030 [BYTES seg15:0x59b3] [BYTES seg15:0x482e seg15:0x2a08 seg15:0x4c76 seg15:0x0 seg15:0xcb0] [BYTES ISPACE.DLL seg7:0x12d8] [ORACLE core-0007] [ORACLE core-0008] | oracle | verified | done | demo |
| WIN-20 | "Analysing Drive" display before the Navigation window | [ORACLE runtime-0001] [BYTES ENG_LANG.DLL STRING 134] id 2141 [BYTES seg15:0x59b3] [ORACLE start-0001] [ORACLE m2-accept-0001] | oracle | understood | done | demo |
| WIN-21 | Navigation window: class IS_NAV, "Inner Space Navigation", 560x350 at 30,30, child layout | [MANUAL General] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 134] id 2140 [BYTES seg7:0x373] [ORACLE start-0001] | oracle | understood | wip | demo |
| WIN-22 | Restore Game dialog (#010b): GAME, PILOT, SHIP, SCORE, description | [MANUAL High Scores] [BYTES ENG_LANG.DLL DIALOG 267] [ORACLE newgame-0001] [BYTES ISPACE.DLL seg10:0x438b] [BYTES seg11:0x7a02] [ORACLE start-0001] [ORACLE m2-accept-0001] [BYTES seg10:0xa118 seg10:0xa184 seg10:0xa255 seg10:0xa265 seg10:0xa2be] [BYTES ENG_LANG.DLL STRING 188] ids 3000–3002 [ORACLE core-0003] | oracle | verified | done | demo |
| WIN-23 | New Game dialog (#0141): PILOT, SHIP, TEAM, PLAY, DRIVE, ZOOM LEVEL, 96x96 ship preview | [MANUAL General] [BYTES ENG_LANG.DLL DIALOG 321] [ORACLE newgame-0001] [BYTES ISPACE.DLL seg10:0x442b] [BYTES ISPACE.DLL seg10:0x436f] [ORACLE start-0001] [ORACLE m2-accept-0001] | oracle | understood | verified | demo |
| WIN-24 | New Demo dialog (#024d): SHIP, TEAM, DRIVE | [MANUAL QuickStart] [BYTES ENG_LANG.DLL DIALOG 589] [BYTES ISPACE.DLL seg10:0xf26] [BYTES seg11:0x7959] | manual | understood | done | unknown |
| WIN-25 | Save Game dialog (#00a7): GAME name | [MANUAL High Scores] [BYTES ENG_LANG.DLL DIALOG 167] [BYTES ISPACE.DLL seg10:0xdc0] [BYTES seg10:0x8568 seg10:0x8585 seg10:0x85a5 seg10:0x8606] [ORACLE core-0003] | oracle | verified | verified | registered |
| WIN-26 | Exit dialog (#00f4): Save & Exit, Exit, Cancel | [MANUAL High Scores] [BYTES ENG_LANG.DLL DIALOG 244] [BYTES ISPACE.DLL seg10:0x103c] [BYTES seg2:0xd85] [ORACLE start-0001] [ORACLE m2-accept-0001] [BYTES seg2:0xe50 seg2:0xe5d] [ORACLE core-0003] | oracle | verified | verified | unknown |
| WIN-27 | Game Settings dialog "Inner Space Options/Setup" (#0064) | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ISPACE.DLL seg9:0x15cc] | manual | located | done | unknown |
| WIN-28 | Audio Options dialog (#03e7) | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] [BYTES ISPACE.DLL seg9:0x2f30 seg9:0x331a] [ORACLE sound-0002] | manual | verified | verified | demo |
| WIN-29 | Display Options dialog (#029a) | [MANUAL Display Options] [BYTES ENG_LANG.DLL DIALOG 666] | manual | none | todo | unknown |
| WIN-30 | Joystick Configuration dialog (#03cf) | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] [BYTES ISPACE.DLL seg9:0x40da] | manual | located | todo | unknown |
| WIN-31 | "Loading ship graphics....please hold on." box (#0065) | [BYTES ENG_LANG.DLL DIALOG 101] | strings | none | todo | unknown |
| WIN-32 | "Resizing graphics...Please hold on." message | [BYTES ENG_LANG.DLL STRING 142] id 2269 [BYTES seg10:0x9a39] | code | understood | todo | unknown |
| WIN-33 | Ambulance Options (To Buy) dialog (#00c2): Options, To Be Done, Add, Remove, Sell.., Total Cost, Credit, Remaining | [MANUAL Resource Management] [BYTES ENG_LANG.DLL DIALOG 194] [BYTES seg16:0x1339 seg16:0x4104 seg16:0x4bd8 seg16:0x5762 seg16:0x44fa seg16:0x590c seg16:0x0] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | verified | unknown |
| WIN-34 | Ship Options (To Sell) dialog (#017a) | [MANUAL Resource Management] [BYTES ENG_LANG.DLL DIALOG 378] [BYTES seg16:0x541c] | manual | located | verified | unknown |
| WIN-35 | New Ship Body dialog (#011e): body and cost | [MANUAL Resource Management] [BYTES ENG_LANG.DLL DIALOG 286] [BYTES ISPACE.DLL seg10:0xf9c] [BYTES seg16:0x1365 seg10:0x82a2] | manual | located | todo | unknown |
| WIN-36 | Ambulance landing scene: the corridor (scene 105 through ISPACE.DLL ordinal 32: the HIGH VOLTAGE plate, the "486" chip, the "Video Card" and "Sound Card" labels from the INI lookups of ISPACE.DLL seg8:0x5c86), the incoming jet seg15:0x3caa, "Incoming Jet", "Approaching Landing Pad..", the descent seg15:0x374c with its shadow, the monitors and panels with their sloped sides; the monitor faces' bezel (seg16:0x27ea) and the SKY TALON's blue flame are [OPEN] | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 134] id 2137 [BYTES ENG_LANG.DLL STRING 134] id 2138 [BYTES seg7:0x5ce] [BYTES seg16:0xcfe] [BYTES seg15:0x302e seg15:0x3caa seg15:0x374c seg16:0x2144] [BYTES ISPACE.DLL seg8:0x0 seg8:0x5c86] [ORACLE core-0003] [ORACLE core-0007] [ORACLE core-0008] | oracle | verified | done | unknown |
| WIN-37 | Icon Watch window (IS_ICON): every icon in the wave | [MANUAL Icons] [BYTES DGROUP:0x52d] [BYTES seg11:0x6e94] [BYTES seg6:0x152b seg7:0x6184 seg13:0x66ca seg2:0x4f0 seg7:0x64ac seg13:0x5a6a] | manual | verified | done | unknown |
| WIN-38 | Ship Watch window (IS_WATCH): position, direction, actions; race time gaps | [MANUAL Dealing With Other Ships] [MANUAL Race Courses] [BYTES DGROUP:0x51f] [BYTES seg11:0x7127] [BYTES seg13:0x4f4e] [BYTES seg13:0x50b0] [BYTES seg13:0x563c] | manual | verified | done | unknown |
| WIN-39 | Watch menu: Icons, One Ship, All Ships | [BYTES ENG_LANG.DLL MENU 101] [BYTES seg2:0x15e0] [BYTES seg11:0x6ea0] [BYTES seg13:0x638a] [BYTES seg13:0x613a] [BYTES seg13:0x6450] | code | verified | done | unknown |
| WIN-40 | IS_SMART window; purpose [OPEN] | [BYTES DGROUP:0x53a] [BYTES seg11:0x6ea0] [BYTES seg2:0x513 seg13:0x638a seg13:0x66d4] [BYTES seg13:0x613a] [BYTES seg13:0x6450] | code | verified | done | unknown |
| WIN-41 | IS_INFO window: the two status panels of the wave HUD | [BYTES DGROUP:0x55c] [BYTES seg11:0xafe] [BYTES seg11:0xca2] [BYTES seg11:0xc5d seg11:0xc97] [BYTES seg11:0x7798] | code | verified | todo | unknown |
| WIN-42 | Online help window (IS_HELP, "Inner Space Online Help"): Main Menus, Radar Display, Search, Prev, Next, OK, See Also | [MANUAL General] [BYTES ENG_LANG.DLL STRING 137] ids 2182–2190 | manual | none | todo | unknown |
| WIN-43 | Dynamic help topics: SPACE SHIPS, USEFUL OBJECTS, HAZARDS, OTHER OBJECTS, TEAMS, KEYBOARD CMDS, HOW TO PLAY, RACING, GAMES, WEAPONS, LAWS | [MANUAL General] [BYTES ENG_LANG.DLL STRING 51] ids 800–809 [BYTES ENG_LANG.DLL STRING 75] id 1198 | manual | none | todo | unknown |
| WIN-44 | Two dynamic help pages per ship: statistics, damage, behaviour, attitudes | [MANUAL General] [BYTES seg17:0x33ee] | manual | understood | done | unknown |
| WIN-45 | Help Search dialog (#0194) | [BYTES ENG_LANG.DLL DIALOG 404] | strings | none | todo | unknown |
| WIN-46 | High-score list "Champions of INNER SPACE": SHIP, SCORE, DATE, STATUS, GAME FILE | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 58] id 925 [BYTES ENG_LANG.DLL STRING 129] ids 2062–2063 [BYTES ENG_LANG.DLL STRING 130] ids 2064–2066 [BYTES seg6:0x6576] [BYTES seg6:0x5de3] | manual | understood | done | unknown |
| WIN-47 | Pre-wave mission briefing: "WAVE n MISSION BRIEFING", directory, icon count, program names | [MANUAL Game Settings] [ORACLE runtime-0001] [BYTES ENG_LANG.DLL STRING 159] id 2537 [BYTES seg9:0x5d19] [ORACLE start-0001] [BYTES seg17:0x33ee seg17:0x3417 seg17:0x3433] | oracle | verified | done | demo |
| WIN-48 | Wave debriefing: "WAVE n MISSION DEBRIEFING", score, captured and destroyed counts, the rating sentence | [BYTES ENG_LANG.DLL STRING 188] id 3003 [BYTES ENG_LANG.DLL STRING 190] id 3035 [BYTES seg9:0x6e00] [BYTES seg9:0x7173 seg9:0x71b3 seg9:0x7fd5 seg9:0x6cc4] [BYTES ENG_LANG.DLL STRING 188] ids 3006–3007 [BYTES ENG_LANG.DLL STRING 189] id 3012 [ORACLE core-0001] | code | verified | done | unknown |
| WIN-49 | Game over screens: GAME OVER, "YOU'RE DEAD, (pilot)" | [BYTES ENG_LANG.DLL STRING 21] id 325 [BYTES ENG_LANG.DLL STRING 127] id 2021 [BYTES seg9:0xddd] [ORACLE core-0001] | code | understood | verified | unknown |
| WIN-50 | Order Inner Space Now! dialog (#02b5): trial day, Serial #, Registration #, More Info.., Order Form.. | [MANUAL Ordering Instructions] [BYTES ENG_LANG.DLL DIALOG 693] [BYTES ISPACE.DLL seg10:0x664] [BYTES seg11:0x79d5] [ORACLE start-0001] [BYTES ISPACE.DLL seg10:0x492] [ORACLE m2-accept-0001] | oracle | verified | verified | demo |
| WIN-51 | Registration Benefits dialog (#031f) with the benefits text | [MANUAL Why Register Inner Space?] [BYTES ENG_LANG.DLL DIALOG 799] [BYTES ENG_LANG.DLL 5000 330] [BYTES ISPACE.DLL seg10:0x5f96] [BYTES seg2:0xe1a] [ORACLE start-0001] [ORACLE m2-accept-0001] | oracle | understood | done | demo |
| WIN-52 | Important Information! dialog (#03dc): licence terms, I Accept, Cancel | [BYTES ENG_LANG.DLL DIALOG 988] [BYTES ENG_LANG.DLL 5000 105] [BYTES ISPACE.DLL seg10:0x124a] [BYTES seg11:0x7a02] [ORACLE m2-accept-0001] | code | understood | done | unknown |
| WIN-53 | Inner Space Plus Pack! dialog (#0750) | [BYTES ENG_LANG.DLL DIALOG 1872] [BYTES ENG_LANG.DLL 5000 138] [BYTES ISPACE.DLL seg10:0x5f96] | strings | located | done | registered |
| WIN-54 | Low-resource dialogs: free GDI resources warning and abort prompt | [BYTES ENG_LANG.DLL STRING 191] id 3043 [BYTES ENG_LANG.DLL STRING 191] id 3042 [BYTES seg7:0x39] | strings | located | todo | unknown |
| WIN-55 | While a game palette exists (DGROUP:0x920e ≠ 0), WM_QUERYNEWPALETTE reselects and realises it and repaints; WM_PALETTECHANGED from another window realises it and calls UpdateColors | [BYTES seg2:0x5cb] [BYTES seg2:0x56d] [BYTES seg2:0x5cb] [ORACLE start-0001] | code | verified | done | unknown |
| WIN-56 | Intro credits: the growing logo, six typed small-capitals entries with lightning bolts, the erase and the logo-only tail | [ORACLE intro-0001] [BYTES seg15:0x7b34] [BYTES seg15:0x7cda] | oracle | verified | done | demo |
| WIN-57 | Intro text pages: name and version heading in the bitmap font, two 11-line pages of #5000 136, "press ESC to play Inner Space.. " | [ORACLE intro-0001] [BYTES ENG_LANG.DLL 5000 136] [BYTES ENG_LANG.DLL STRING 133] id 2119 [BYTES seg15:0x6890] | oracle | verified | done | demo |
| WIN-58 | Intro "Basic Key Commands" page: heading and 11 key rows in the bitmap font with graded colours | [ORACLE intro-0001] [BYTES ENG_LANG.DLL STRING 133] id 2120 [BYTES ENG_LANG.DLL STRING 77] [BYTES seg15:0x6b52] | oracle | verified | done | demo |
| WIN-59 | Capture dissolve: the captured icon dissolves within 0.4 s on screen and in its IS_ICON row, which stays black; a shattered icon's row shows four quarter pictures | [BYTES seg7:0x3a42 seg7:0x65aa] [ORACLE core-0002] | oracle | understood | verified | unknown |

## NAV: Navigation, directories and waves

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| NAV-01 | Drive list in New Game: C: to Z: probed, A: and B: never; entries `L: label`, unlabelled drives `Unknown_HD` | [MANUAL General] [ORACLE newgame-0001] [ORACLE start-0001] [BYTES ISPACE.DLL seg10:0x2104] | oracle | verified | done | demo |
| NAV-02 | Directory tree: lower case, sorted, green root, yellow real directories, red locked levels; double-click expands | [MANUAL General] [ORACLE newgame-0001] [BYTES seg6:0x38cd seg6:0x39e8 seg6:0x386a seg6:0x389e seg6:0x3909 seg6:0x3a04 seg6:0x1f22 seg6:0x2305 seg6:0x49c0 seg6:0x4b44 seg11:0x3fd4 seg6:0x4d8c] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-03 | Directory walk with findfirst/findnext (attr 0x15), one level ahead of the expanded node | [ORACLE newgame-0001] [BYTES seg5:0x352] [BYTES seg5:0x364] [BYTES DGROUP:0x1260] [BYTES seg6:0x37ef seg6:0x3831 seg6:0x3931 seg6:0x5020 seg6:0x387f seg6:0x388f seg6:0x45be seg6:0x5065] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-04 | Directory status line: icons and files counted, visited or not, "No apps in this directory" | [MANUAL General] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 59] ids 938–943 [BYTES seg6:0x5bb5 seg6:0x5bc3 seg6:0x58a1 seg6:0x58b8 seg6:0x5a82 seg6:0x5a87 seg6:0x598c seg6:0x5994] [ORACLE newgame-0002] | oracle | verified | done | demo |
| NAV-05 | File pane: program names in lower case, multicolumn | [ORACLE newgame-0001] [BYTES seg6:0x420a seg6:0x426a] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-06 | Icon preview: the first program's icon at 2x | [ORACLE newgame-0001] [BYTES seg6:0x444e seg6:0x4469 seg6:0x5bea seg6:0x5bf8] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-07 | Icon count per directory from ExtractIcon count queries on *.exe and *.dll | [ORACLE newgame-0001] [BYTES seg6:0x442a seg6:0x442c seg6:0x43d8 seg6:0x4473] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-08 | List-text flag digits after each directory name (DEEP110): depth, sub-state and visit state | [ORACLE newgame-0001] [BYTES seg6:0x4118 seg6:0x38c7 seg6:0x38cd seg6:0x39e8] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-09 | Enter: fly through a gate into the chosen directory | [MANUAL General] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 134] id 2143 [BYTES seg6:0x3f4c seg6:0x3f8e seg6:0x3a2a seg6:0x3a2f seg6:0x5524 seg6:0x55bd] [ORACLE newgame-0002] | oracle | verified | wip | demo |
| NAV-10 | Built-in levels in the tree: demon's gate, dodge city - duel, grand prix - race, lazy loop - race, sdi speedway - race | [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 47] ids 736–742 [BYTES ENG_LANG.DLL STRING 47] id 750 [BYTES ENG_LANG.DLL STRING 48] id 760 [BYTES seg6:0x3f4c seg6:0x3f8e seg6:0x3a2a seg6:0x3a2f seg6:0x5524 seg6:0x55bd] [ORACLE newgame-0002] | oracle | verified | verified | demo |
| NAV-11 | RACE box: Solo/2/3/4 Ships, Normal/Difficult/Dangerous!, 1/5/10 Laps, Fastest..Slowest or Same Ships | [MANUAL Race Courses] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 135] ids 2145–2159 [BYTES ENG_LANG.DLL STRING 136] ids 2160–2165 [BYTES seg6:0x23d4] [ORACLE newgame-0002] | oracle | located | verified | demo |
| NAV-12 | DUEL box: 1/2/3 Opponents, difficulty, Toughest..Weakest | [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 135] ids 2146–2159 [BYTES ENG_LANG.DLL STRING 136] ids 2160–2169 [BYTES seg6:0x23d4] [ORACLE newgame-0002] | oracle | located | verified | demo |
| NAV-13 | A wave per entered directory: its programs' icons, hazards and ships | [MANUAL General] [MANUAL Your Mission] [BYTES seg9:0x3202] [BYTES seg9:0x9b0 seg9:0x0 seg9:0x2a seg9:0x114] | manual | verified | done | unknown |
| NAV-14 | Wave counter and START OF WAVE; first 3–5 waves easy; difficulty most noticeable above wave 7 | [MANUAL Game Settings] [BYTES ENG_LANG.DLL STRING 21] id 324 [BYTES seg6:0x11ec seg9:0x323a] [BYTES seg14:0x232 seg9:0x5fbf] | manual | verified | wip | unknown |
| NAV-15 | Entry and exit gates; the player may leave through the gate at any time (no icon-count test); the OUT sign blinks once the wave is done (NAV-20) | [BYTES ENG_LANG.DLL 5000 101] [BYTES ENG_LANG.DLL STRING 10] id 156 [BYTES ENG_LANG.DLL STRING 37] id 585 [BYTES seg9:0x22b4 seg9:0x3202 seg9:0x5cca] [BYTES seg12:0x633e seg12:0x1776 seg12:0x1dca seg12:0x2288 seg10:0x3ea2 seg10:0x4b2e] [ORACLE wave-0001] | oracle | verified | done | unknown |
| NAV-16 | Completed-directory state ("This directory is complete") | [BYTES ENG_LANG.DLL STRING 48] id 765 [BYTES seg6:0x598c seg6:0x5994] [BYTES seg7:0x5ae8 seg7:0x5a46] [BYTES seg6:0x9102] | strings | verified | done | unknown |
| NAV-17 | Demo directory limit: "play will be limited to only a few directories" | [BYTES ENG_LANG.DLL STRING 145] id 2315 | strings | none | todo | demo |
| NAV-18 | Briefing remarks on the wave: viruses, hazard mix, hazard blocks, spinning hazards, big directories | [BYTES ENG_LANG.DLL STRING 75] ids 1190–1193 [BYTES ENG_LANG.DLL STRING 141] id 2242 | strings | none | done | unknown |
| NAV-19 | One directory record (0x297 bytes: path, roster indices, object counts) per entered directory, kept in the saved game | [BYTES seg6:0x36ce] [BYTES seg6:0x36b6 seg6:0x36e4] [BYTES seg7:0x5ae8 seg9:0xb2a seg9:0x2828] | code | verified | verified | unknown |
| NAV-20 | Exit sign: once no live icon is left the gate posts blink OUT_SIGN every 400 ms | [BYTES seg12:0x1b3b seg12:0x1b5d seg12:0x1c58] | code | verified | done | unknown |
| NAV-21 | Leaving: a player passing between the gate posts leaves through seg12:0x2288 and the wave ends 1000 ms later whatever icons remain; other objects that drift through leave the wave and an icon that does so counts as destroyed; then state 8 or the debriefing (state 2, LASTGAME) | [BYTES seg12:0x1dca seg12:0x1e35 seg12:0x2288 seg12:0x24e2 seg7:0x610 seg7:0x6dd seg9:0x6bc2 seg9:0x6cc4] [ORACLE core-0001] | code | verified | verified | unknown |
| NAV-22 | Race wave end: every other ship with word +0x32 = 0 is credited with every icon still live (M6) | [BYTES seg9:0x6be3 seg9:0x6c22] | code | verified | done | unknown |
| NAV-23 | Gate award: a rock or icon in the 8-entry hit history of the last 200 frames that vanishes through the gate plays 0x73, posts message 0x70 and adds 800; message 0x70's text is [OPEN] | [BYTES seg7:0x18cd seg7:0x196a seg8:0x81f8] | code | understood | done | unknown |

## FLT: Flight model

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| FLT-01 | Thrust along the heading, using fuel | [MANUAL QuickStart] [BYTES ENG_LANG.DLL 5000 301] [ORACLE runtime-0001] [BYTES seg13:0x224 seg13:0x233 seg11:0x6600 seg11:0x6607] [BYTES seg11:0x1d3a seg11:0x1d55] [BYTES seg11:0x641f] | oracle | verified | done | demo |
| FLT-02 | Turning at the ship's turn rate | [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 16] id 255 [BYTES seg13:0x61b seg13:0x620 seg13:0x654 seg13:0x688] | manual | verified | done | unknown |
| FLT-03 | Braking | [MANUAL QuickStart] [BYTES seg11:0x608e seg11:0x6097] | manual | verified | done | unknown |
| FLT-04 | OverThruster / turbo thrust: extra thrust at high fuel cost | [MANUAL QuickStart] [MANUAL Race Courses] [BYTES seg11:0x63e2 seg11:0x63ee] | manual | verified | done | unknown |
| FLT-05 | Auto braking: brake whenever thrust stops | [MANUAL Game Settings] [BYTES seg11:0x608e seg11:0x6097] | manual | verified | done | unknown |
| FLT-06 | Drift with drag when auto braking is off | [MANUAL Game Settings] [BYTES seg11:0x6117 seg11:0x611c seg11:0x6143 seg11:0x6167] | manual | verified | done | unknown |
| FLT-07 | Mass from armour, thruster and tank; heavier ships turn slower, use more fuel, top out lower | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL STRING 16] ids 254–255 [BYTES ENG_LANG.DLL STRING 17] ids 256–269 [BYTES seg14:0x22b9 seg14:0x22c2 seg14:0x1e50 seg14:0x1e8a seg13:0x25f seg13:0x268] [BYTES seg11:0x1bcc] | manual | verified | done | unknown |
| FLT-08 | Collisions with rocks and objects | [MANUAL QuickStart] [BYTES ENG_LANG.DLL 5000 302] [BYTES ISPACE.DLL seg2:0x3c] [BYTES seg8:0x50aa seg8:0x52b6 seg8:0x6afa seg8:0x546c seg10:0x7dd4 seg13:0xb7d] [ORACLE core-0001] | oracle | verified | done | unknown |
| FLT-09 | Loss of control after capturing a virused icon, until auto-repair purges it | [MANUAL Icons] [BYTES seg13:0x18d7 seg13:0x1917 seg13:0x195d seg13:0x19c7] [BYTES ENG_LANG.DLL STRING 41] id 652 [BYTES ENG_LANG.DLL STRING 107] ids 1700–1701 | manual | verified | done | unknown |
| FLT-10 | Loss of control after eating a doughnut | [BYTES ENG_LANG.DLL 5000 125] | strings | none | done | unknown |
| FLT-11 | Body-thrusting ships: frames animate instead of a thruster flame | [MANUAL Editing Ship Bitmaps] [BYTES seg13:0x341 seg13:0x378] [BYTES seg14:0x1f41 seg14:0x1f5a seg14:0x21da seg11:0xb122] | manual | verified | done | unknown |
| FLT-12 | Wings modelled as thin planes and the fuselage as a cone; wings shield the fuselage | [MANUAL Editing Ship Bitmaps] | manual | none | todo | unknown |
| FLT-13 | Game time scales with the frame rate; calibrated for 36 frames/s | [MANUAL Game Settings] [BYTES seg7:0xb32] [BYTES seg7:0xcd3 seg13:0x255 seg13:0x224 seg13:0x233] | manual | verified | done | unknown |
| FLT-14 | Being pulled by a fan | [BYTES ENG_LANG.DLL STRING 33] id 515 [BYTES ENG_LANG.DLL STRING 137] id 2179 [BYTES seg12:0x58fb] | code | verified | done | unknown |
| FLT-15 | The wave world wraps: x past DGROUP:0x5a0 × 8 and y past DGROUP:0x5a2 × 8 return to 0, negative values to the far edge | [BYTES seg8:0x1b54] [BYTES DGROUP:0x5a0] [BYTES seg8:0x1bdc seg8:0x1be0] | code | verified | done | unknown |
| FLT-16 | Knock-back tumble: a gun-shot hit on a live ship sets the tumble flag and locks out control until now + 12 × damage (120 × for a pool-8 target); a fuel-weapon pickup tumbles for 1200 ms; UNCERTAINTY tumbles every other ship for 3500 ms; the per-frame heading step of seg13:0xd7–0x13b [OPEN] | [BYTES seg8:0x7a95 seg8:0x7ad6 seg8:0x7b00 seg13:0x1edb seg11:0x9e05] [BYTES seg8:0x68a5] | code | verified | done | unknown |
| FLT-17 | Tail smoke: a ship on screen with Engine below 50 starts a grey puff behind it (seg7:0x5b68, one of 20 shared records), which the smoke mover seg7:0x5e04 grows through the five strip cells and ends at counter 54; the puff's birth point against core-0005 is [OPEN] | [BYTES seg13:0x6dd seg7:0x5b68 seg7:0x5e04 DGROUP:0x58bc] [ORACLE core-0005] [ORACLE core-0006] | oracle | verified | done | demo |

## WPN: Weapons

Every weapon ENG_LANG names (strings 186–207 and the descriptions in #5000 110–130). The Noble Weapons are in DMN. #5000 138, the Plus Pack text, lists ten weapons as new. Those rows say registered.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| WPN-01 | Gun: shots in the thrust colour (ship byte +0xe3 from design +0x44 picks the brush row); DOUBLE GUNS upgrade with the barrel offsets of MASTER.BOD +0x1e/+0x1f | [MANUAL QuickStart] [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL STRING 75] id 1185 [BYTES ENG_LANG.DLL STRING 143] id 2285 [BYTES seg11:0x4e0a seg11:0x5011 seg11:0x51a8 seg8:0x3aec seg8:0x3688 seg8:0x6f3c] [BYTES seg14:0x21d0 seg14:0x1380 seg16:0x3f6b] [ORACLE wave-0001] [ORACLE core-0002] [ORACLE core-0006] | oracle | verified | verified | unknown |
| WPN-02 | NO WEAPON (empty weapon system) | [BYTES ENG_LANG.DLL STRING 12] id 186 | strings | none | done | unknown |
| WPN-03 | RING OF DEATH: ring of fiery explosions around the ship; heavy fuel use | [BYTES ENG_LANG.DLL STRING 12] id 187 [BYTES ENG_LANG.DLL 5000 110] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x8a42] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-04 | GRAPPLING HOOK: pulls objects in, swings them as a shield, releases as a slingshot | [BYTES ENG_LANG.DLL STRING 12] id 188 [BYTES ENG_LANG.DLL 5000 111] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x947a] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-05 | LIGHTNING: electric damage; rocks store and discharge charge | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 12] id 189 [BYTES ENG_LANG.DLL 5000 112] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x9fdc] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-06 | SNOWBALLS: fuel-made, moderate damage, cools hot objects | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 12] id 190 [BYTES ENG_LANG.DLL 5000 113] [BYTES seg13:0x1318 seg7:0x40c4 seg7:0x570a] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-07 | FIREBALLS: fuel-made, damage, heats objects | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 12] id 191 [BYTES ENG_LANG.DLL 5000 114] [BYTES seg13:0x1318 seg7:0x40c4 seg7:0x570a] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-08 | TARGETTING MISSILES: pursue the selected target, dodge obstacles | [BYTES ENG_LANG.DLL STRING 13] id 192 [BYTES ENG_LANG.DLL 5000 115] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-09 | HEATSEEKER MISSILES: seek hot objects, may return to the launcher | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 13] id 193 [BYTES ENG_LANG.DLL 5000 116] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-10 | RADAR-GUIDED MISSILES: seek the closest object in range | [BYTES ENG_LANG.DLL STRING 13] id 194 [BYTES ENG_LANG.DLL 5000 117] [BYTES seg11:0x7c12 seg12:0x0 seg12:0x586 seg12:0x7c0 seg10:0x22cc] [ORACLE wave-0001] [BYTES seg11:0xac86 seg8:0x1cbe seg13:0xd6c] [ORACLE core-0002] | oracle | verified | done | unknown |
| WPN-11 | DEATH HEADS: rear mines that seek heat, shoot, then explode with a shock blast | [BYTES ENG_LANG.DLL STRING 13] id 195 [BYTES ENG_LANG.DLL 5000 118] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] [BYTES seg8:0x5ab0 seg13:0x16ac] | oracle | verified | done | registered |
| WPN-12 | REAR-DEPLOYED MINES: damage and a stunning shock blast | [BYTES ENG_LANG.DLL STRING 13] id 196 [BYTES ENG_LANG.DLL 5000 119] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] [BYTES seg8:0x5ab0 seg13:0x16ac] | oracle | verified | done | unknown |
| WPN-13 | DUMB MISSILES: straight line; shock blast on a near miss | [BYTES ENG_LANG.DLL STRING 13] id 197 [BYTES ENG_LANG.DLL 5000 120] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] [BYTES seg8:0x5ab0 seg13:0x16ac] | oracle | verified | done | unknown |
| WPN-14 | FIRE DEMONS: spinning heat-seekers that shoot fire all round | [BYTES ENG_LANG.DLL STRING 13] id 198 [BYTES ENG_LANG.DLL 5000 121] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-15 | WILDCARD DEFENSE: turns threatening objects in range into harmless fruit | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 13] id 199 [BYTES ENG_LANG.DLL 5000 122] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x9078] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-16 | BATTERIES: heat-seekers that discharge lightning at a hot object | [BYTES ENG_LANG.DLL STRING 13] id 200 [BYTES ENG_LANG.DLL 5000 123] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-17 | HANDCUFFS: forcefield rope between two objects; Enforcers drag offenders out | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 13] id 201 [BYTES ENG_LANG.DLL 5000 124] [BYTES seg11:0x947a] [ORACLE core-0009] | oracle | understood | done | unknown |
| WPN-18 | DOUGHNUTS: eaten cause loss of control, else explode; best against Enforcers | [BYTES ENG_LANG.DLL STRING 13] id 202 [BYTES ENG_LANG.DLL 5000 125] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] [BYTES seg8:0x5ab0 seg13:0x16ac] | oracle | verified | done | unknown |
| WPN-19 | PROTECTIVE PELLETS: fast interceptors of nearby threats | [BYTES ENG_LANG.DLL STRING 13] id 203 [BYTES ENG_LANG.DLL 5000 126] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-20 | BEER BOTTLES: straight-line projectiles that smash into a shock blast | [BYTES ENG_LANG.DLL STRING 13] id 204 [BYTES ENG_LANG.DLL 5000 127] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] [BYTES seg8:0x5ab0 seg13:0x16ac] | oracle | verified | done | registered |
| WPN-21 | BOOMERANGS: return to the sender if they miss; reusable when caught | [BYTES ENG_LANG.DLL STRING 13] id 205 [BYTES ENG_LANG.DLL 5000 128] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-22 | SPUD MISSILES: heavy flying potatoes | [BYTES ENG_LANG.DLL STRING 13] id 206 [BYTES ENG_LANG.DLL 5000 129] [BYTES ENG_LANG.DLL 5000 138] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | registered |
| WPN-23 | THROWING STARS: light, fast, high damage | [BYTES ENG_LANG.DLL STRING 13] id 207 [BYTES ENG_LANG.DLL 5000 130] [BYTES seg11:0x7c12 seg12:0x0] [ORACLE core-0009] | oracle | verified | done | unknown |
| WPN-24 | Weapon effects on icons: burn, crack, smash, freeze, melt; frozen icons need thawing before capture; the cracks carry into later waves through the briefing's loop; the pool-5 mover seg7:0x40c4 (FIREBALLS and SNOWBALLS) and a live melt against the oracle are [OPEN] | [MANUAL Icons] [MANUAL Dealing With Other Ships] [BYTES seg13:0x174d] [BYTES seg7:0x233c seg7:0x26c4] [BYTES seg7:0x4d86 seg7:0x4ffe seg7:0x477e seg7:0x5660 seg7:0x2512] [ORACLE core-0002] [ORACLE core-0003] | oracle | verified | done | unknown |
| WPN-25 | Each ship starts with an initial weapon | [MANUAL General] [MANUAL Customizing Ships] [ORACLE probe-0001] | oracle | none | done | unknown |
| WPN-26 | Full version: more than 20 weapons | [MANUAL Why Register Inner Space?] [BYTES ENG_LANG.DLL 5000 330] | manual | none | done | registered |
| WPN-27 | Generic damage and destruction: a hit adds its amount to damage (pool 15 ignored; an object already past max_damage takes no more, except in pool 9); once damage > max_damage, on_destroy runs. The generic destroy handler blanks the object's screen square when seg8:0x7ba8 allows, fills effect-table fragment entries (count from blast_size, other values scaled by Detail), sets state 1 and calls the sound wrapper with sound 0x45 | [BYTES seg7:0x2652] [BYTES seg12:0x274a] [BYTES seg12:0x2816 seg12:0x28ec] [] | code | understood | done | unknown |
| WPN-28 | Gun shots ricochet off rocks: a shot keeps flying after a hit, plays 0x11 and lives about 20 frames (lifetime 102, age +5 per frame) | [BYTES seg8:0x3aec] [ORACLE core-0002] | oracle | understood | verified | unknown |
| WPN-29 | Effect types 6 and 7: a gun hit's spark (25 pieces from seg7:0x342e, a 3 × 3 grid of 2 × 2 squares for one frame, then the cut squares) and the break-up burst seg8:0x9694 of a destroyed pickup, drawn with the 20 effect brushes; an oracle type-6 break-up frame by frame is [OPEN] | [BYTES seg7:0x342e seg8:0x9694 seg8:0x7d2 DGROUP:0x2414 DGROUP:0x576c] [ORACLE core-0002] | oracle | verified | done | demo |
| WPN-30 | A missile's end: the fuse seg12:0x99e after the lock frames; a contact plays 0x06, 0x08 and 0x45; a fuse end plays 0x45 (the oracle plays it twice [OPEN]); a natural end is silent in the oracle (the port's 0x45 is the sound-admission item [OPEN]) | [BYTES seg12:0x99e seg12:0x274a seg12:0x2b0d] [ORACLE core-0002] [ORACLE core-0005] [ORACLE core-0006] | oracle | verified | done | demo |

## HAZ: Hazards

Every hazard ENG_LANG names: strings 2170–2181 (plurals 12170–12181), plus rocks, viruses and the blocks.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| HAZ-01 | Viruses: plasma balls that infect icons with lightning, strike nearby objects, then recharge | [MANUAL Hazards] [BYTES ENG_LANG.DLL 5000 304] [BYTES ENG_LANG.DLL STRING 11] id 170 [BYTES seg12:0x532c seg10:0xa26] [ORACLE hazards-0001] | oracle | verified | done | unknown |
| HAZ-02 | Virused icons: a virused capture costs 1.00 icon of resources, scores nothing and hands the ship to the computer pilot (FLT-09) | [MANUAL Icons] [BYTES ENG_LANG.DLL 5000 321] [BYTES seg13:0x18d7 seg13:0x18e5 seg3:0xfdd] [BYTES ENG_LANG.DLL STRING 41] id 652 | manual | verified | done | unknown |
| HAZ-03 | Rocks: various sizes, massive and hard; hot rocks melt icons (seg7:0x4d86); a live melt against the oracle is [OPEN] | [MANUAL QuickStart] [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL 5000 302] [BYTES ENG_LANG.DLL STRING 10] id 153 [ORACLE runtime-0001] [BYTES seg7:0x5090 seg7:0x5163 seg7:0x5171 seg7:0x521b seg7:0x5196 seg7:0x400c seg7:0x3f65] [BYTES seg7:0x4d86] [ORACLE core-0005] | oracle | verified | done | demo |
| HAZ-04 | FIRE BLOCK | [BYTES ENG_LANG.DLL STRING 136] id 2170 [BYTES seg12:0x390e seg9:0x18a4] [ORACLE hazards-0002] [ORACLE hazards-0003] | oracle | verified | done | unknown |
| HAZ-05 | SNOW BLOCK | [BYTES ENG_LANG.DLL STRING 136] id 2171 [BYTES seg12:0x390e seg9:0x18a4] [ORACLE hazards-0002] [ORACLE hazards-0003] | oracle | verified | done | unknown |
| HAZ-06 | COURSE FLAG | [BYTES ENG_LANG.DLL STRING 136] id 2172 [MANUAL Race Courses] [BYTES seg4:0x215c] [BYTES seg12:0x390e] | strings | verified | done | unknown |
| HAZ-07 | WALL | [BYTES ENG_LANG.DLL STRING 136] id 2173 [MANUAL Race Courses] [BYTES seg12:0x390e] | strings | verified | done | unknown |
| HAZ-08 | GUN TURRET (help keyword Turrets) | [BYTES ENG_LANG.DLL STRING 136] id 2174 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0001] [BYTES seg10:0x18b0] [ORACLE hazards-0002] | oracle | verified | done | unknown |
| HAZ-09 | MINE LAYER | [BYTES ENG_LANG.DLL STRING 136] id 2175 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-10 | MISSILE LAUNCHER | [BYTES ENG_LANG.DLL STRING 137] id 2176 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0001] [BYTES seg10:0x18b0] [ORACLE hazards-0002] [ORACLE hazards-0003] | oracle | verified | done | unknown |
| HAZ-11 | FLAME THROWER | [BYTES ENG_LANG.DLL STRING 137] id 2177 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0001] [BYTES seg10:0x18b0] [ORACLE hazards-0002] | oracle | verified | done | unknown |
| HAZ-12 | SNOW BLOWER | [BYTES ENG_LANG.DLL STRING 137] id 2178 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0001] [BYTES seg10:0x18b0] [ORACLE hazards-0002] | oracle | verified | done | unknown |
| HAZ-13 | FAN | [BYTES ENG_LANG.DLL STRING 137] id 2179 [BYTES ENG_LANG.DLL STRING 33] id 515 [BYTES seg12:0x58fb] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-14 | DOUGHNUT LAUNCHER | [BYTES ENG_LANG.DLL STRING 137] id 2180 [MANUAL Laws of Inner Space] [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [BYTES seg10:0x18b0] [ORACLE hazards-0002] [ORACLE hazards-0003] | oracle | verified | done | unknown |
| HAZ-15 | BATTERY LAUNCHER | [BYTES ENG_LANG.DLL STRING 137] id 2181 [BYTES seg12:0x5636 seg12:0x6dea seg10:0x2ffa] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-16 | Gate Block: the name of a gate post | [BYTES ENG_LANG.DLL STRING 23] id 362 [BYTES seg3:0x1855-0x1882] [BYTES seg9:0x11cd-0x1240] | code | verified | done | unknown |
| HAZ-17 | Hazard Block (help keyword Blocks) | [BYTES ENG_LANG.DLL STRING 23] id 363 [BYTES ENG_LANG.DLL STRING 75] id 1192 [BYTES seg9:0x18a4] [ORACLE hazards-0002] [ORACLE hazards-0003] | oracle | verified | done | unknown |
| HAZ-18 | Hazard count by wave and difficulty; Gentle has fewer objects | [MANUAL Game Settings] [MANUAL Race Courses] [BYTES seg9:0x3202 seg9:0x41b7 seg9:0x4896] [ORACLE hazards-0001] [ORACLE hazards-0002] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-19 | Hazard summary text: harmless or shooting at nearby ships, how hard to destroy | [BYTES ENG_LANG.DLL STRING 190] id 3025 [BYTES seg17:0x7614] [ORACLE hazards-0001] [ORACLE hazards-0002] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-20 | Rock break-up: a big rock past max_damage whose heat was above 6 before the hit splits into three small rocks (mass 350, extent 168, max_damage 300, heat 9) at fixed offsets; a small rock past max_damage is destroyed | [BYTES seg7:0x5171 seg7:0x5179 seg7:0x521b seg7:0x5450 seg7:0x5196 seg7:0x51af] | code | verified | done | unknown |
| HAZ-21 | Special places: hazards set in rings round a centre (up to five places, a second ring from higher levels) that turn at the place's rate; a ring's guns fire by the place's type | [BYTES seg9:0x4896 seg12:0x7006 seg12:0x6ed8] [ORACLE hazards-0002] [ORACLE hazards-0004] | oracle | verified | done | unknown |
| HAZ-22 | A revisited directory keeps its hazards: counts, classes, places (radius in units of 80), damage and ring angles come back from the directory record; every hazard outside a ring moves by half its extent per visit | [BYTES seg9:0x44ff seg9:0x1fc7 seg9:0x1813] [ORACLE hazards-0002] | oracle | verified | done | unknown |

## SHIP: Ship systems and powerups

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| SHIP-01 | Ship systems Engine, Gun, Thruster and a fourth that is Wings, Cloak or Shield by design, each with its own damage word | [MANUAL General] [BYTES ENG_LANG.DLL STRING 53] ids 840–844 [BYTES seg8:0x4a1e seg8:0x4a99 seg8:0x4b07 seg8:0x4a2a seg8:0x4c78 seg8:0x4c9a] [ORACLE wave-0001] | oracle | verified | done | unknown |
| SHIP-02 | Auto-repair every 181 frames with the design's Repair System: needs fuel above 90 units (the manual says 15 %; the gap is [OPEN]), +2 per step for the player, 2 fuel per step, lamp 3 (wings) never regrows; completion messages for Gun and Thruster (string 517) | [MANUAL Special Ship Systems] [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 33] id 517 [BYTES seg11:0x1d7c seg11:0x1d97 seg11:0x1ebd seg11:0x1edc seg11:0x1e08 seg11:0x1dd9 seg11:0x1e97] [ORACLE core-0001] | oracle | verified | done | unknown |
| SHIP-03 | Cloaking: invisible to ships, no capture or weapons but the gun, uses fuel, drops out under damage | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 65] id 1031 [BYTES ENG_LANG.DLL STRING 65] id 1033 [BYTES seg11:0x4c72 seg11:0x1c83 seg13:0x1737 seg11:0xac9e seg14:0x1fd6 seg14:0x21ea] [ORACLE probe-0001] [BYTES seg11:0x4c72 seg11:0x1c83] [ORACLE core-0010] | oracle | verified | done | unknown |
| SHIP-04 | Shielding: multi-frame ships only, extra damage resistance, no capture or weapons but the gun, no fuel; the shield drops when system 3 falls below 50 or a wing is torn off | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 65] id 1030 [BYTES ENG_LANG.DLL STRING 65] id 1032 [BYTES seg14:0x1f9f seg14:0x21f2] [BYTES seg11:0x4b00] [BYTES seg10:0x7328 seg11:0x4b97] [ORACLE core-0005] | oracle | verified | done | unknown |
| SHIP-05 | Perspective shifting: trade places with a teammate in the wave | [MANUAL Special Ship Systems] [BYTES seg11:0xaece] [ORACLE ships-0001] | manual | verified | done | unknown |
| SHIP-06 | Wings torn off by damage: the wing's cell cut from the sheet by ISPACE.DLL ordinal 15, the torn piece flying off, the words +0x20/+0x22 to 19/7 at the second wing, the repair at a visit; the wing taunts (M5) and the repaired SKY TALON sprite against core-0006 are [OPEN] | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL STRING 24] ids 373–383 [BYTES seg8:0x4b23 seg8:0x4bc2 seg8:0x2cd8 seg8:0x2da6 seg8:0x33c2] [BYTES seg8:0x2e5d seg10:0x7370 seg16:0x35db] [ORACLE core-0001] [ORACLE core-0006] | oracle | verified | done | demo |
| SHIP-07 | Ship on fire (almost dead): must buy a new body in the ambulance | [MANUAL Resource Management] [BYTES seg16:0x8e4 seg16:0x1365] [BYTES seg16:0x1365 seg10:0x82a2] | manual | located | wip | unknown |
| SHIP-08 | Damage warnings "DANGER: ENGINE TROUBLE. REPAIR OR ABORT MISSION." and "DANGER: GUN/THRUSTER FAILURE. REPAIR OR ABORT MISSION." (" MISSION" only when the window is wider than 700); the condition word GOOD/FAIR/BAD/SORRY SHAPE is SHIP-21 | [BYTES ENG_LANG.DLL STRING 9] id 134 [BYTES ENG_LANG.DLL STRING 9] id 135 [BYTES ENG_LANG.DLL STRING 33] id 519 [BYTES seg3:0x1351 seg3:0xd2d seg3:0xd5d] [BYTES ENG_LANG.DLL STRING 8] id 127 [BYTES ENG_LANG.DLL STRING 9] ids 128–129 [ORACLE core-0001] | code | verified | verified | unknown |
| SHIP-09 | Powerups: GUNS, THRUSTERS and ENGINE/GUN/THRUST/WING ARMOUR, each bought while its byte is below 5 at (b + 4)·100 (−200 from the third); the byte starts at 0, so there are five stages where the manual says 4 | [MANUAL Resource Management] [MANUAL Why Register Inner Space?] [BYTES ENG_LANG.DLL STRING 124] ids 1969–1978 [BYTES seg16:0x502e seg16:0x4030 seg8:0x4a2a] [ORACLE wave-0001] [BYTES seg16:0x4030 seg16:0x502e] | oracle | verified | done | registered |
| SHIP-10 | Ship roster: over 100 ships in the full version; the demo allows only the Transformer | [MANUAL Why Register Inner Space?] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 146] id 2326 [BYTES ENG_LANG.DLL STRING 146] id 2327 | oracle | none | done | registered |
| SHIP-11 | Ship list from MASTER.BOD and MASTER.SHP: the demo's MASTER.SHP holds 118 ships; the New Game list shows 61 | [ORACLE newgame-0001] [BYTES seg14:0x3eda] | oracle | located | done | demo |
| SHIP-12 | Toughness ratings BEYOND REASON .. DEFENSELESS | [BYTES ENG_LANG.DLL STRING 45] ids 709–719 [BYTES ENG_LANG.DLL STRING 46] ids 720–722 [BYTES DGROUP:0x952] | strings | located | done | unknown |
| SHIP-13 | Mass, speed and turning descriptors (MASSIVE .. MOVES LIKE A COW) | [BYTES ENG_LANG.DLL STRING 49] ids 770–783 | strings | none | todo | unknown |
| SHIP-14 | Opponents matched to the quality of the player's ship | [MANUAL Editing Ship Bitmaps] [BYTES seg14:0x2300 seg14:0x3274] | manual | verified | done | unknown |
| SHIP-15 | Damage to ships is scaled by 7/8; damage to the player's ship then by (DGROUP:0x9000 + 6)/8 | [BYTES seg8:0x45e0] [BYTES seg8:0x4865 seg8:0x4887 seg8:0x496d seg8:0x49a9] [ORACLE core-0001] | code | verified | verified | unknown |
| SHIP-16 | Special abilities are properties of the ship and combine: pull-off wings (body flag 0x04), cloak (SHP +0x09 bit 0x08), shield (body flag 0x02, needs both wings); no ship in MASTER.SHP has both cloak and shield, and CapsLock tests the shield first. The ability word DGROUP:0x96fa only names the fourth lamp's row, by precedence wings (3), cloak (4), shield (5), none (0xffff) | [BYTES seg14:0x1d8c] [ORACLE core-0005] [ORACLE core-0010] | oracle | verified | done | unknown |
| SHIP-17 | Design values from MASTER.SHP and MASTER.BOD: Fuel Tank × 40, Thruster × 5, strength = body base × 10 × (armor/4 + 100)/100 (also pool word +0x44, and / 22 into +0x48) | [BYTES seg14:0x1e50] [BYTES seg14:0x1d1c] [BYTES seg14:0x1b25 seg14:0x1915 seg14:0x1997 seg14:0x3cc] | code | verified | done | unknown |
| SHIP-18 | The ship's picture: the body bitmap of IGRAPHIC.DLL #4000 rendered by ISPACE.DLL ordinal 2 into a 16-heading sheet of two rows, scaled by Size; the materialise effect at the wave entry; the thrust flame (ISPACE.DLL ordinal 18) pasted into the sheet; Size ≠ 1 and the SHP 0x20 flame row [OPEN] | [BYTES ISPACE.DLL seg6:0x11c seg5:0x66ea seg6:0x5e76] [BYTES seg14:0x11a8 seg7:0x1208 seg7:0x158e seg11:0xb09c] [ORACLE wave-0001] [ORACLE win98-0001] [BYTES ISPACE.DLL seg6:0x0 ISPACE.DLL seg6:0x5e76 ISPACE.DLL seg5:0x66ea] [BYTES seg10:0x6ee6 seg10:0x5c42 seg10:0x5d3c seg10:0x16ba seg11:0xb09c seg14:0x1ed6 seg14:0x1f09] [ORACLE core-0011] | oracle | verified | done | unknown |
| SHIP-19 | Death: engine health below 1 (unless the attacker is the ship itself or pool 11) sets the ship dead and tumbling with an 8-entry explosion and a 6 s wreck that explodes through the destroy handler; the player's rating becomes ×4/5 (½ under the demo pilot) | [BYTES seg8:0x4c9a seg16:0x8e4 seg16:0xa2d seg16:0xaac seg16:0xabc seg13:0x14b seg8:0x4662] [ORACLE core-0001] | code | verified | done | unknown |
| SHIP-20 | Gun damage slows the gun: each repair pass sets the gun delay to max(27, 4·(75 − gun health))/27 and the gun fires only when the delay has passed since the last shot | [BYTES seg11:0x1e44 seg11:0x1e62 seg11:0x4e51] [BYTES seg11:0x1e44] | code | verified | done | unknown |
| SHIP-21 | Ship condition GOOD / FAIR / BAD / SORRY SHAPE from the mean of the system words (over 70, 45, 27), stored as save header +0x15e, shown in Restore Game (string 3002) and in the ambulance's arrival line (2021 for a dead ship) | [BYTES seg6:0x9137 seg6:0x91b3 seg10:0xa184 seg10:0xa2be seg15:0x560a seg16:0x1014] [BYTES ENG_LANG.DLL STRING 20] ids 311–315 [BYTES ENG_LANG.DLL STRING 188] id 3002 [ORACLE core-0003] | oracle | verified | done | unknown |
| SHIP-22 | The ship between waves: the wave end writes each ship's roster record (systems, fuel/40, credit/10 capped, resources, weapons, wings) and the next placement copies it back with fuel = 40 × roster +0x1c | [BYTES seg9:0x2b5d seg14:0x1430] [ORACLE core-0001] [ORACLE core-0003] | oracle | understood | verified | unknown |

## TEAM: Teams and attitudes

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| TEAM-01 | Avengers: team behaviour (e.g. Sky Talon, Transformer, Biplane) | [MANUAL Avengers] [BYTES ENG_LANG.DLL 5000 306] [MANUAL Dealing With Other Ships] [BYTES seg4:0x7412 seg13:0x842f] | manual | understood | done | unknown |
| TEAM-02 | Predators: team behaviour (e.g. Jaguar, Tiger, Shark) | [MANUAL Predators] [BYTES ENG_LANG.DLL 5000 307] [MANUAL Dealing With Other Ships] [BYTES seg4:0x6b7f seg4:0x35d3 seg13:0x796d] | manual | understood | done | unknown |
| TEAM-03 | Fuzzy Ones: team behaviour (e.g. Rubber Duck, Teddy Bear) | [MANUAL Fuzzy Ones] [BYTES ENG_LANG.DLL 5000 308] [MANUAL Dealing With Other Ships] [BYTES seg13:0x8709 seg4:0x3546 seg13:0x8020 seg4:0x6700] | manual | understood | done | unknown |
| TEAM-04 | Pirates: team behaviour (e.g. Rogue, Grim Reaper, Scoundrel, Lackey) | [MANUAL Pirates] [BYTES ENG_LANG.DLL 5000 309] [MANUAL Dealing With Other Ships] [BYTES seg4:0x3572 seg4:0x7c06] | manual | understood | done | unknown |
| TEAM-05 | Enforcers: team behaviour (e.g. Patrolman, Interceptor, Terminator) | [MANUAL Enforcers] [BYTES ENG_LANG.DLL 5000 313] [MANUAL Dealing With Other Ships] [BYTES seg13:0xa6bc] [BYTES ENG_LANG.DLL STRING 189] id 3013 [BYTES seg9:0x7ffd-0x8096] | manual | verified | done | unknown |
| TEAM-06 | Knights: team behaviour (e.g. Samurai, Excalibur, Dolphin, ZenMaster) | [MANUAL Knights] [BYTES ENG_LANG.DLL 5000 310] [MANUAL Dealing With Other Ships] [BYTES seg4:0x33dc seg4:0x4ac2 seg13:0x79c9 seg13:0x6a8f] | manual | understood | done | unknown |
| TEAM-07 | Speed Demons: team behaviour (e.g. Screaming Rod, Viper, Thunderbird) | [MANUAL Speed Demons] [BYTES ENG_LANG.DLL 5000 311] [MANUAL Dealing With Other Ships] [BYTES seg11:0x5cd7 seg4:0x60e5] | manual | understood | done | unknown |
| TEAM-08 | Renegades: team behaviour (e.g. Outlaw Falcon, Midnight Dragon) | [MANUAL Renegades] [BYTES ENG_LANG.DLL 5000 312] [MANUAL Dealing With Other Ships] [BYTES seg4:0x4881 seg13:0x6940 seg13:0x8ffa seg4:0x4594] | manual | understood | done | unknown |
| TEAM-09 | Team names from INSPACE.INI [Teams] Team1..Team8 | [ORACLE newgame-0001] [BYTES INSPACE.INI] [BYTES seg13:0x218a] | oracle | understood | done | demo |
| TEAM-10 | New Game TEAM field follows the ship (TRANSFORMER: AVENGERS) | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg10:0x41cc] | oracle | understood | done | demo |
| TEAM-11 | Attitude to the player shown in the target display: friend, neutral, enemy | [MANUAL General] [BYTES seg3:0xf4] [ORACLE ships-0001] | manual | understood | done | unknown |
| TEAM-12 | Relation levels NEMESIS, HOSTILE, NEUTRAL, FRIENDLY, ALLY | [BYTES ENG_LANG.DLL STRING 37] ids 580–584 [BYTES seg3:0xf4] [ORACLE ships-0001] | strings | understood | done | unknown |
| TEAM-13 | Ship attitude to friends (LOYAL, HELPFUL, FRIENDLY, DISINTERESTED) and enemies (PSYCHOPATHIC, HOSTILE, UNFRIENDLY, DISINTERESTED) | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL STRING 16] ids 246–253 [BYTES seg14:0x2032 seg14:0x1589 seg13:0x26d6 seg13:0x2876] | manual | understood | done | unknown |
| TEAM-14 | Consequences: attacks make enemies of the victim's friends, defending makes friends, killers face revenge | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 54] ids 850–857 [BYTES ENG_LANG.DLL STRING 189] id 3013 [BYTES seg9:0x7ffd-0x8096] [BYTES ENG_LANG.DLL STRING 56] ids 881–882 [BYTES seg9:0x8838] [BYTES seg13:0x2714 seg4:0x702e] | manual | verified | done | unknown |
| TEAM-15 | Game violence follows the player's violence: DGROUP:0x9432, raised by the player's hits and decayed by seg7:0x2128 on seg7:0x914's tick, scales the next wave's load | [MANUAL Dealing With Other Ships] [BYTES seg11:0x527a seg11:0xacd8 seg9:0x2a17] [BYTES seg7:0x2128 seg7:0x914 DGROUP:0x9432] [ORACLE core-0003] | oracle | verified | done | unknown |
| TEAM-16 | Memory of past encounters ("I Remember That You Killed a ...") | [BYTES ENG_LANG.DLL STRING 190] id 3033 [BYTES ENG_LANG.DLL STRING 128] id 2046 [BYTES ENG_LANG.DLL STRING 57] ids 900–907 [BYTES seg4:0x702e] | strings | understood | done | unknown |
| TEAM-17 | Team relations overview: the debriefing's relations paragraph (string 789); strings 320 and 898 are help pages | [BYTES ENG_LANG.DLL STRING 21] id 320 [BYTES ENG_LANG.DLL STRING 57] id 898 [BYTES ENG_LANG.DLL STRING 50] id 789 [BYTES seg9:0x8455] | strings | understood | done | unknown |
| TEAM-18 | When the player targets a ship while DGROUP:0x92e8 = 0, seg3:0xf4 loads TEAMMATE (string 322) into DGROUP:0x960a for a ship of the player's team, and otherwise passes the target's team and DGROUP:0x960a to seg13:0x218a, which reads that team's name from [Teams] | [BYTES seg3:0xf4] [BYTES ENG_LANG.DLL STRING 21] id 322 [BYTES seg13:0x24aa] | code | understood | done | unknown |

## LAW: Laws, Enforcers and the Hall of Justice

The nine crimes of the Laws of Inner Space topic, with the charge text the Hall of Justice reads (strings 1093–1107), then the charges the manual does not list.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| LAW-01 | Crime: Stealing Doughnuts from an Enforcer (charge "Taking An Enforcer's Doughnut") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1102 [BYTES ENG_LANG.DLL STRING 61] id 961 [BYTES seg13:0x320e] | manual | verified | done | unknown |
| LAW-02 | Crime: Destroying Doughnut Launchers ("Destroying Doughnut Dispensors") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 70] id 1104 [BYTES ENG_LANG.DLL STRING 61] id 962 [BYTES seg8:0x6559] [BYTES seg8:0x779b] | manual | verified | done | unknown |
| LAW-03 | Crime: Attacking a Fleeing Ship ("Attacking The Defenseless") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1101 [BYTES ENG_LANG.DLL STRING 60] id 950 [BYTES seg4:0x5fd8] [BYTES seg4:0x61ac] | manual | verified | done | unknown |
| LAW-04 | Crime: Taking a Dead Ship's Resource Pack ("Removing Evidence") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1100 [BYTES ENG_LANG.DLL STRING 36] id 572 [BYTES seg13:0x1f90] | manual | verified | done | unknown |
| LAW-05 | Crime: Destroying Good (Non-virused) Icons ("Destroying An Icon") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1099 [BYTES ENG_LANG.DLL STRING 36] id 570 [BYTES seg8:0x653b] [BYTES seg8:0x7761] [BYTES seg7:0x4b95] | manual | verified | done | unknown |
| LAW-06 | Crime: Unsportsmanlike Conduct ("Unsportsmanlike Race Conduct") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 70] id 1106 [BYTES ENG_LANG.DLL STRING 61] id 963 [BYTES seg13:0x1879] | manual | verified | done | unknown |
| LAW-07 | Crime: Resisting Arrest | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 70] id 1105 [BYTES seg13:0xaa22] | manual | verified | done | unknown |
| LAW-08 | Crime: Attacking An Enforcer ("Firing Upon An Officer", "Murdering An Enforcer") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1103 [BYTES ENG_LANG.DLL STRING 69] id 1098 [BYTES seg4:0x7636] [BYTES seg4:0x6356] | manual | verified | done | unknown |
| LAW-09 | Crime: Reckless Thrusting ("Thrusting Recklessly") | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 69] id 1093 [BYTES ENG_LANG.DLL STRING 61] id 964 [BYTES seg8:0x5eeb] | manual | verified | done | unknown |
| LAW-10 | Charge: "Using Excessive Force" | [BYTES ENG_LANG.DLL STRING 61] id 960 [BYTES seg4:0x5fd8] [BYTES seg4:0x61ac] | strings | verified | done | unknown |
| LAW-11 | Charge: "Being An Idiot" ("It's Been A Slow Day") | [BYTES ENG_LANG.DLL STRING 70] id 1107 [BYTES ENG_LANG.DLL STRING 70] id 1108 [BYTES seg16:0x6d50] | strings | verified | done | unknown |
| LAW-12 | Enforcers act only on crimes they witness | [MANUAL Laws of Inner Space] [BYTES seg13:0xb80a] | manual | verified | done | unknown |
| LAW-13 | Patrol Class (Patrolman, Constable): patrol, warn, call an Interceptor | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 46] id 730 [BYTES seg13:0xa78e] | manual | verified | done | unknown |
| LAW-14 | Intercept Class (Interceptor, Lethal Weapon): handcuff and escort out the gate | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 35] id 551 [BYTES seg13:0xa98a] | manual | verified | done | unknown |
| LAW-15 | Terminator Class (Terminator, Eliminator): destroy those who resist | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 37] id 576 [BYTES seg13:0xac37] | manual | verified | done | unknown |
| LAW-16 | Enforcer warnings and lines | [BYTES ENG_LANG.DLL STRING 35] ids 550–558 [BYTES ENG_LANG.DLL STRING 54] ids 860–863 [BYTES seg13:0xa6bc] [BYTES seg3:0x6ec] | strings | verified | done | unknown |
| LAW-17 | Arrest: handcuffed and escorted to the Hall of Justice; roughed up when resisting | [MANUAL Laws of Inner Space] [BYTES seg7:0x652] [BYTES seg13:0xa98a] [BYTES seg12:0x23fd] | manual | verified | done | unknown |
| LAW-18 | Outstanding arrest warrant brings another Enforcer later | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 19] id 291 [BYTES ENG_LANG.DLL STRING 122] id 1940 [BYTES seg13:0xb93a] | manual | verified | done | unknown |
| LAW-19 | Hall of Justice: charges, arrest event and punishment by prior arrests, severity and wealth | [MANUAL Laws of Inner Space] [BYTES ENG_LANG.DLL STRING 57] ids 908–911 [BYTES ENG_LANG.DLL STRING 58] ids 912–923 [BYTES ENG_LANG.DLL STRING 46] id 723 [BYTES seg16:0x697f] [BYTES seg16:0x6afe] [BYTES seg16:0x6ebf] | manual | verified | done | unknown |
| LAW-20 | Punishments: fine in icons, confiscation, insults | [BYTES ENG_LANG.DLL STRING 46] id 725 [BYTES ENG_LANG.DLL STRING 46] id 726 [BYTES ENG_LANG.DLL STRING 40] ids 630–637 [BYTES seg16:0x697f] [BYTES seg16:0x6afe] [BYTES seg16:0x6ebf] | code | verified | done | unknown |
| LAW-21 | Team lawfulness: Knights lawful, Pirates flout the law | [MANUAL Laws of Inner Space] [BYTES seg4:0x5f7b] | manual | verified | done | unknown |
| LAW-22 | No Enforcers in duel directories | [MANUAL Duelling] [BYTES seg13:0xb705] | manual | verified | done | unknown |
| LAW-23 | Taking race icons without winning is illegal | [MANUAL Race Courses] [BYTES seg13:0xae7c] [BYTES seg13:0x1863] | manual | verified | done | unknown |
| LAW-24 | Enforcers arrest computer ships too ("Arresting %D For") | [BYTES ENG_LANG.DLL STRING 32] id 508 [BYTES seg3:0x2bc1] [BYTES seg13:0xaad2] | strings | verified | done | unknown |

## ECO: Ambulance, credit and fuel

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| ECO-01 | Ambulance call: dispatch, busy and no-credit replies | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 7] id 110 [BYTES ENG_LANG.DLL STRING 22] id 348 [BYTES ENG_LANG.DLL STRING 72] id 1136 [BYTES seg7:0x5ce] [BYTES seg16:0xb4e seg16:0xb92 seg16:0xbd7 seg16:0xbef seg11:0x6fcc seg3:0xcbb] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | verified | unknown |
| ECO-02 | Icon resources become credit on landing ("TRANSFERRING ... ICONS") | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 74] id 1173 [BYTES ENG_LANG.DLL STRING 74] id 1174 [BYTES seg16:0x1149 seg16:0x11f2] [ORACLE wave-0001] | oracle | verified | done | unknown |
| ECO-03 | Basic and wing repairs, available in debt | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 158] id 2516 [BYTES ENG_LANG.DLL STRING 158] id 2517 [BYTES seg16:0x4bd8] [ORACLE wave-0001] | oracle | verified | done | unknown |
| ECO-04 | Refuelling in the ambulance, available in debt | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 74] id 1176 [BYTES ENG_LANG.DLL STRING 74] id 1177 [BYTES seg16:0x4d6b seg16:0x1776] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | done | unknown |
| ECO-05 | Deep debt: the ambulance stops coming | [MANUAL Resource Management] [BYTES seg16:0xb92 seg16:0xbac] [BYTES seg16:0xb92] | manual | verified | done | unknown |
| ECO-06 | Buying weapons: affordable items only; weapon limit, sell before buying more; the bought weapon is loaded by seg12:0x6d64 into the next free slot | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 127] id 2023 [BYTES ENG_LANG.DLL STRING 127] id 2024 [BYTES seg16:0x5104 seg16:0x44fa seg10:0x1fb2] [BYTES seg12:0x6d64] [ORACLE wave-0001] [ORACLE core-0006] | oracle | verified | verified | unknown |
| ECO-07 | Selling weapons | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 73] id 1159 [BYTES seg16:0x541c] | manual | located | done | unknown |
| ECO-08 | Reloading missiles | [MANUAL General] [BYTES ENG_LANG.DLL STRING 75] id 1186 [BYTES ENG_LANG.DLL STRING 74] id 1182 [BYTES seg16:0x5169] [ORACLE wave-0001] | oracle | verified | done | unknown |
| ECO-09 | New body: forced when on fire, any body including other teams', team unchanged | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 55] id 865 [BYTES ENG_LANG.DLL STRING 55] id 866 [BYTES seg16:0x1365 seg16:0x139f] | manual | verified | wip | unknown |
| ECO-10 | Demo refuses to sell powerful items | [BYTES ENG_LANG.DLL STRING 146] id 2320 [BYTES ENG_LANG.DLL STRING 146] id 2321 [BYTES seg16:0x44fa] | code | verified | verified | demo |
| ECO-11 | Cost and credit readouts (TOTAL COST OF WORK, YOUR CREDIT IS NOW) | [BYTES ENG_LANG.DLL STRING 74] id 1179 [BYTES ENG_LANG.DLL STRING 73] id 1158 [BYTES seg16:0x5762 seg16:0x0 seg6:0x1010] [ORACLE core-0003] | oracle | located | done | unknown |
| ECO-12 | Other ships use the ambulance: the computer shop spends the ship's resources on repairs, upgrades and weapons; "%D HAS LANDED.." and "REFUELING %D..." belong to the player's own visit | [MANUAL Resource Management] [BYTES ENG_LANG.DLL STRING 75] id 1184 [BYTES ENG_LANG.DLL STRING 159] id 2540 [BYTES seg16:0x32a0] [BYTES seg16:0x3b18 seg16:0xf37 seg16:0x1723] | manual | verified | done | unknown |
| ECO-13 | Icon capture by flying into the icon; resources gained | [MANUAL Icons] [MANUAL QuickStart] [BYTES ENG_LANG.DLL STRING 36] id 574 [BYTES ENG_LANG.DLL STRING 36] id 575 [BYTES seg13:0x16ac seg13:0x1836 seg13:0x1842 seg13:0x1ae7 seg3:0xe21] [ORACLE wave-0001] [ORACLE core-0002] | oracle | verified | verified | unknown |
| ECO-14 | Resource packs left by dead ships | [BYTES ENG_LANG.DLL STRING 58] id 926 [BYTES ENG_LANG.DLL STRING 43] id 680 [BYTES seg13:0x4ba0 seg13:0x498e] | strings | understood | done | unknown |
| ECO-15 | Icon fragments | [BYTES ENG_LANG.DLL STRING 56] id 892 [BYTES seg7:0x2768 seg7:0x32d0] | strings | none | done | unknown |
| ECO-16 | Fuel tanks: captured by flying over; volatile, may explode | [MANUAL QuickStart] [BYTES ENG_LANG.DLL 5000 301] [BYTES ENG_LANG.DLL STRING 10] id 155 [BYTES seg13:0x1c42 seg13:0x1c90 seg13:0x1cb5] [BYTES seg12:0xae4 seg12:0xdc4 seg12:0xe5c] | manual | verified | done | unknown |
| ECO-17 | Fuel use by thrust, weapons, repair, cloak and turbo | [MANUAL Special Ship Systems] [BYTES ENG_LANG.DLL 5000 301] [BYTES seg11:0x1d55 seg11:0x1c83 seg13:0x135e seg11:0x1dd9] [ORACLE core-0003] | oracle | verified | done | unknown |
| ECO-18 | Low fuel warning "FUEL LEVEL LOW. SEEK FUEL ASAP" and fuel readout | [BYTES ENG_LANG.DLL STRING 8] id 121 [BYTES ENG_LANG.DLL STRING 59] id 935 [BYTES seg3:0xcee] | strings | located | done | unknown |
| ECO-19 | Ambulance visit (state 6): the condition line (SHIP-21) or "YOU'RE DEAD", TRANSFERRING, resources into credit, the forced body for a dead ship, the Ambulance Options dialog, the charge with no floor, refuel +16 and repairs +2 per 50 ms (repairs end at 101 from an odd value), then "Repairs Complete" (string 138) | [BYTES seg16:0x1014 seg16:0x1149 seg16:0x11f2 seg16:0x1365 seg16:0x1a87 seg16:0x1776 seg16:0x150d seg16:0x872] [BYTES ENG_LANG.DLL STRING 9] id 138 [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | done | unknown |
| ECO-20 | Ambulance flight: dispatched at 1400 frames, parked at the gate post nearest the ship, slows to v/3 per frame below distance 120, stops and picks up, gives up beyond 140, steers on 2 frames of 8 | [BYTES seg16:0xbef seg16:0xc44 seg16:0x271 seg16:0x43c seg16:0x5f9 seg16:0x649 seg7:0xc61] [ORACLE core-0003] | oracle | verified | verified | unknown |
| ECO-21 | Start credit: a new game's player starts with 1.50 icons of credit and no resources (roster +0x02 = 15, +0x04 = 0) | [BYTES seg14:0x3cc seg14:0x3d8] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | verified | unknown |
| ECO-22 | Capture value: (damage × −90)/210 + 100 hundredths of a resource, shown as "x.y RESOURCE GAINED." | [BYTES seg13:0x1ae7] [ORACLE core-0002] | oracle | understood | verified | unknown |
| ECO-23 | Ambulance re-entry: the sphere returns 3.0 s after DGROUP:0x6da8 with sound 0x27, drops the ship beside it, moves off through states 8 and 9 and parks | [BYTES seg16:0x33a2 seg16:0x3306 seg16:0x5f9] [ORACLE core-0003] [ORACLE core-0004] | oracle | understood | verified | unknown |

## AI: Computer ships and defenders

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| AI-01 | Computer pilots capture, attack, defend, refuel and flee by team and attitude | [MANUAL Dealing With Other Ships] [BYTES seg4:0x78 seg4:0xbde] [ORACLE ships-0001] | manual | verified | done | unknown |
| AI-02 | Commands are requests: friendly, idle ships comply; refusal replies | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 116] ids 1850–1855 [BYTES ENG_LANG.DLL STRING 117] ids 1856–1871 [BYTES ENG_LANG.DLL STRING 118] ids 1872–1874 [BYTES ENG_LANG.DLL STRING 121] ids 1920–1924 [BYTES seg13:0x81c2] [BYTES seg13:0x8570] | manual | verified | done | unknown |
| AI-03 | Activity reports on request ("Capturing ...", "Fleeing From ...") | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 29] ids 456–463 [BYTES ENG_LANG.DLL STRING 30] ids 464–479 [BYTES ENG_LANG.DLL STRING 31] ids 480–495 [BYTES ENG_LANG.DLL STRING 32] ids 496–511 [BYTES ENG_LANG.DLL STRING 33] ids 512–516 [BYTES ENG_LANG.DLL STRING 66] ids 1040–1048 [BYTES seg3:0x1d0a] | manual | understood | done | unknown |
| AI-04 | Messages from ships: help requests, progress, challenges | [MANUAL General] [BYTES ENG_LANG.DLL STRING 88] ids 1404–1407 [BYTES ENG_LANG.DLL STRING 189] id 3020 [BYTES seg3:0x6ec] [BYTES seg13:0x8570] | manual | understood | done | unknown |
| AI-05 | Fight challenges accepted or declined | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 21] ids 332–335 [BYTES ENG_LANG.DLL STRING 22] ids 336–338 [BYTES ENG_LANG.DLL STRING 23] ids 354–358 [BYTES seg13:0x915c] | manual | verified | done | unknown |
| AI-06 | Defenders: launched by icons every 10 s from the second wave on, more of them at higher levels; they attack whoever hits their icon or their owner; when their icon leaves play they fly to the gate and leave | [MANUAL Icons] [BYTES ENG_LANG.DLL 5000 305] [BYTES ENG_LANG.DLL STRING 10] id 154 [BYTES seg13:0x9a18] [BYTES seg13:0x9ae8] [BYTES seg8:0x9464 seg8:0x8256 seg8:0x99ce seg8:0x95f2] [ORACLE ships-0006] | oracle | verified | done | unknown |
| AI-07 | Captured icon's defenders orbit and defend the player and take Alt commands | [MANUAL Icons] [BYTES ENG_LANG.DLL 5000 305] [BYTES seg13:0x1b5e seg13:0x1ba4 seg13:0x1bba] [BYTES ENG_LANG.DLL STRING 36] id 575 [BYTES seg11:0x70bb] [ORACLE ships-0006] | oracle | verified | done | unknown |
| AI-08 | Mid-wave arrivals announced (Pirate, Knight, Patrolman) | [BYTES ENG_LANG.DLL STRING 44] ids 695–703 [BYTES ENG_LANG.DLL STRING 45] ids 704–707 [BYTES ENG_LANG.DLL STRING 46] id 730 [BYTES seg4:0x7e2a seg13:0xae68] | strings | verified | done | unknown |
| AI-09 | All ships oppose viruses | [MANUAL Hazards] [BYTES seg13:0x7ba2] | manual | understood | done | unknown |
| AI-10 | Pirates steal and loot | [MANUAL Pirates] [BYTES ENG_LANG.DLL STRING 190] id 3031 [BYTES ENG_LANG.DLL STRING 44] id 701 [BYTES seg4:0x41cc seg13:0x3008 seg4:0x7e2a] | manual | verified | done | unknown |
| AI-11 | Faster ships' pilots think faster: the think has no per-ship pace; a design's speed enters through the steer's pace, set by its turn word | [MANUAL Editing Ship Bitmaps] [BYTES seg13:0x3f9 seg13:0x616 seg4:0xbde] | manual | verified | done | unknown |
| AI-12 | Death lines and duel taunts | [BYTES ENG_LANG.DLL STRING 66] ids 1050–1055 [BYTES ENG_LANG.DLL STRING 67] id 1056 [BYTES ENG_LANG.DLL STRING 107] ids 1710–1711 [BYTES ENG_LANG.DLL STRING 108] ids 1712–1727 [BYTES ENG_LANG.DLL STRING 109] ids 1728–1743 [BYTES ENG_LANG.DLL STRING 110] ids 1744–1747 [BYTES seg4:0x7636] [BYTES seg3:0x2282 seg3:0x1d0a] | strings | verified | done | unknown |

## RACE: Races and duels

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| RACE-01 | Race-track directories in play: multi-lap race, the winner takes the icons | [MANUAL Race Courses] [BYTES ENG_LANG.DLL STRING 121] id 1930 [BYTES ENG_LANG.DLL STRING 121] id 1932 [BYTES seg4:0x215c] [BYTES seg9:0x3a4e] | manual | verified | done | unknown |
| RACE-02 | Test track Lazy Loop - RACE (enterable in the demo) | [MANUAL Race Courses] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 47] id 740 [BYTES ENG_LANG.DLL STRING 48] id 764 [BYTES seg6:0x3f4c seg6:0x3f8e seg6:0x3a2a seg6:0x3a2f] | oracle | verified | done | demo |
| RACE-03 | Test track SDi Speedway - RACE | [MANUAL Race Courses] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 47] id 741 [BYTES ENG_LANG.DLL STRING 146] id 2323 [BYTES seg6:0x3f4c seg6:0x3f8e seg6:0x3a2a seg6:0x3a2f] | oracle | verified | done | registered |
| RACE-04 | Test track Grand Prix - RACE | [MANUAL Race Courses] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 47] id 742 [BYTES ENG_LANG.DLL STRING 146] id 2323 [BYTES seg6:0x3f4c seg6:0x3f8e seg6:0x3a2a seg6:0x3a2f] | oracle | verified | done | registered |
| RACE-05 | Race options: competitors, course difficulty, length, competitor speed | [MANUAL Race Courses] [BYTES seg6:0x23d4] [BYTES seg6:0x31d3 seg6:0x3339 seg9:0x3db6 seg9:0x3dbd] | manual | verified | done | unknown |
| RACE-06 | Refuel at the start and end of every race | [MANUAL Race Courses] [BYTES seg9:0x6db0] | manual | verified | done | unknown |
| RACE-07 | Race runs until every ship finishes | [MANUAL Race Courses] [BYTES seg4:0x2db0] | manual | verified | done | unknown |
| RACE-08 | Weapons stay enabled in races; more hazards on higher waves | [MANUAL Race Courses] [BYTES seg9:0x4119] | manual | verified | done | unknown |
| RACE-09 | Race HUD: PREPARE TO RACE, GO, LAP, BEST LAP, LAPS TO GO, PLACE, RACE TIME, FINAL TIME | [BYTES ENG_LANG.DLL STRING 138] ids 2194–2204 [BYTES seg11:0x41bc] [ORACLE race-0002] | strings | verified | done | unknown |
| RACE-10 | Ship Watch time gaps updated at each flag | [MANUAL Race Courses] [BYTES ENG_LANG.DLL STRING 68] ids 1080–1085 [BYTES seg4:0x204f] | manual | verified | done | unknown |
| RACE-11 | Race records per ship and course: best lap, 5 and 10 laps, human and computer | [MANUAL Race Records] [BYTES ENG_LANG.DLL 5000 137] [BYTES ENG_LANG.DLL STRING 130] ids 2067–2070 [BYTES seg6:0x8cb2] | manual | verified | wip | unknown |
| RACE-12 | Record sentences in the debriefing (course and lap records); no announcement is made during the race | [BYTES ENG_LANG.DLL STRING 141] ids 2252–2255 [BYTES ENG_LANG.DLL STRING 142] ids 2256–2265 [BYTES ENG_LANG.DLL STRING 189] id 3015 [BYTES ENG_LANG.DLL STRING 189] id 3016 [BYTES seg9:0x7a81] [ORACLE race-0002] | strings | verified | done | unknown |
| RACE-13 | Race course descriptions and strategy hints | [BYTES ENG_LANG.DLL STRING 101] ids 1600–1605 [BYTES ENG_LANG.DLL STRING 131] ids 2084–2088 [BYTES seg17:0x7a07] | strings | verified | done | unknown |
| RACE-14 | Start gun; waiting for the start | [BYTES ENG_LANG.DLL 5000 103] [BYTES ENG_LANG.DLL STRING 68] id 1086 [BYTES seg11:0x4630] [ORACLE race-0001] | strings | verified | done | unknown |
| RACE-15 | Duel directories (- DUEL, Dodge City): the gate shuts when the last opponent has entered and reopens when the opponents fall, no call-in takes effect, no Enforcers; only Dodge City has no icons | [MANUAL Duelling] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 47] id 750 [BYTES ENG_LANG.DLL STRING 146] id 2323 [BYTES seg6:0x351d seg6:0x3569 seg6:0x3208 seg6:0x3262] [BYTES seg13:0xae83 seg4:0x7071] [ORACLE duel-0001] | oracle | verified | done | registered |
| RACE-16 | Duel arena briefing | [BYTES ENG_LANG.DLL 5000 104] [BYTES seg9:0x5ee7] | strings | verified | done | unknown |
| RACE-17 | Invitation to Dodge City | [BYTES ENG_LANG.DLL STRING 40] id 629 [BYTES seg12:0x2308] | strings | verified | done | unknown |
| RACE-18 | Duel result summary (hits, damage, margin) | [BYTES ENG_LANG.DLL STRING 124] id 1983 [BYTES ENG_LANG.DLL STRING 125] ids 1984–1997 [BYTES ENG_LANG.DLL STRING 189] id 3018 [BYTES seg9:0x7e0e] [ORACLE duel-0001] | strings | verified | done | unknown |
| RACE-19 | Race place: 1 + the number of other ships ahead by \|laps\| × flags per lap + flag index, ties broken by the smaller word at DGROUP:0x8e48 + 2i; a ship counts only with ship-record byte +0xec ≠ 0 and pool state 0; computed only while the player's pool-14 byte +0x51 is 0 | [BYTES seg4:0x8b82] | code | understood | done | unknown |
| RACE-20 | Race bonus to score and rating, n = ships − 1: place 1 with n ≠ 0 ((9 − DGROUP:0x94aa) × n + 4 × (DGROUP:0x94a8 + 5)) × 500; place 2 with n > 1 (8 + DGROUP:0x94a8) × 500 + (8 − DGROUP:0x94aa) × n × 200; 16-bit products; none when the player's laps − DGROUP:0x9ea0 = 1 | [BYTES seg4:0x2da2] | code | understood | done | unknown |

## DMN: Inner Demon and Noble Weapons

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| DMN-01 | Black hole: the Inner Demon pulls the player in from time to time ("APPROACHING EVENT HORIZON") | [MANUAL Inner Demon] [MANUAL General] [BYTES ENG_LANG.DLL STRING 127] id 2029 [BYTES ENG_LANG.DLL STRING 146] id 2322 | manual | none | todo | registered |
| DMN-02 | Demon battle is a dream: no lasting damage, return as on entry | [MANUAL Inner Demon] | manual | none | todo | registered |
| DMN-03 | Dragons curled around energy balls; feed them energy | [MANUAL Inner Demon] | manual | none | todo | registered |
| DMN-04 | The demon wields the Noble Weapons; win them by working out how | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 122] id 1942 [BYTES ENG_LANG.DLL STRING 67] id 1065 [BYTES ENG_LANG.DLL STRING 138] id 2207 | manual | none | todo | registered |
| DMN-05 | Ambulance mini Inner Demon game for practice | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 146] id 2322 | manual | none | todo | registered |
| DMN-06 | ENLIGHTENMENT | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 14] id 208 [BYTES ENG_LANG.DLL 5000 131] | manual | none | todo | registered |
| DMN-07 | UNCERTAINTY | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 14] id 209 [BYTES ENG_LANG.DLL 5000 132] | manual | none | todo | registered |
| DMN-08 | ATTRACTIVE FORCE | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 14] id 211 [BYTES ENG_LANG.DLL 5000 134] | manual | none | todo | registered |
| DMN-09 | REPULSIVE FORCE | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 14] id 210 [BYTES ENG_LANG.DLL 5000 133] | manual | none | todo | registered |
| DMN-10 | INNER FORCE: Unify Forces in the ambulance once both forces are held | [MANUAL Inner Demon] [BYTES ENG_LANG.DLL STRING 14] id 212 [BYTES ENG_LANG.DLL 5000 135] [BYTES ENG_LANG.DLL STRING 124] id 1970 [BYTES ENG_LANG.DLL STRING 124] id 1971 [BYTES seg16:0x4bd8] | manual | located | todo | registered |
| DMN-11 | Noble Weapons cannot be bought or sold | [MANUAL Inner Demon] | manual | none | todo | registered |
| DMN-12 | Demon's Gate: final challenge once all icons are done or with all Noble Weapons | [MANUAL General] [MANUAL Inner Demon] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 48] ids 760–762 [BYTES ENG_LANG.DLL 5000 102] | oracle | none | todo | registered |
| DMN-13 | Game completion text ("YOU'VE DONE IT", "PREPARE TO LEAVE INNER SPACE") | [MANUAL General] [BYTES ENG_LANG.DLL STRING 133] id 2126 [BYTES ENG_LANG.DLL STRING 127] id 2022 [BYTES ENG_LANG.DLL STRING 191] id 3044 | manual | none | todo | unknown |

## SET: Settings dialogs

Every control of the Game Settings (#0064), Audio Options (#03e7), Display Options (#029a) and Joystick Configuration (#03cf) dialogs. The Detail Settings topic covers the Game Settings detail group.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| SET-01 | Game Settings: Master Volume scrollbar (Softer/Louder) | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-02 | Game Settings: sound system No Sound, Standard Sound, Dynamic Sound, 3D Dynamic Sound | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 140] ids 2233–2236 | manual | none | todo | unknown |
| SET-03 | Game Settings: Audio.. button | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-04 | Game Settings: Display.. button | [MANUAL QuickStart] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-05 | Game Settings: Joystick.. button | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-06 | Game Settings: Quickload Always, Mid-Wave, Never | [MANUAL Detail Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 140] ids 2225–2227 | manual | none | todo | unknown |
| SET-07 | Game Settings: Play Detail Highest, High, Medium, Low | [MANUAL Detail Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 139] ids 2221–2223 [BYTES ENG_LANG.DLL STRING 140] id 2224 | manual | none | todo | unknown |
| SET-08 | Game Settings: Zoom Level 2x, 1x, 1/2x | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 140] ids 2230–2232 [BYTES seg6:0xb07] [ORACLE core-0011] | manual | understood | done | unknown |
| SET-09 | Game Settings: Enhanced Graphics | [MANUAL Detail Settings] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-10 | Game Settings: Ship Auto Braking | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] | manual | none | todo | unknown |
| SET-11 | Game Settings: Difficulty Gentle, Easier, Normal, Harder, Extreme! | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 65] ids 1035–1039 | manual | none | todo | unknown |
| SET-12 | Game Settings: Play Speed scrollbar, 4 frames/s to Full Out ("Play Speed %s") | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ISPACE.DLL DGROUP:0x874] [BYTES ISPACE.DLL seg9:0x2242] | manual | understood | done | unknown |
| SET-13 | Game Settings: Normal Speed button | [BYTES ENG_LANG.DLL DIALOG 100] | strings | none | todo | unknown |
| SET-14 | Game Settings: read-only Language, Sound FX and Voice FX (Normal or Compressed), version and release date | [BYTES ENG_LANG.DLL DIALOG 100] [BYTES ENG_LANG.DLL STRING 145] id 2309 [BYTES ENG_LANG.DLL STRING 145] id 2314 | strings | none | todo | unknown |
| SET-15 | Audio: Sound FX | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-16 | Audio: Voice Effects | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-17 | Audio: Music Soundtrack | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-18 | Audio: Effects vs. Music scrollbar | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-19 | Audio: Mix Channels 1–8 | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-20 | Audio: Stereo Effect drop-down; values [OPEN] (strings 2413–2416 Minimal, Less, Normal, More fit) | [BYTES ENG_LANG.DLL DIALOG 999] [BYTES ENG_LANG.DLL STRING 151] ids 2413–2415 [BYTES ENG_LANG.DLL STRING 152] id 2416 | strings | none | todo | unknown |
| SET-21 | Audio: Keep Sounds in Memory (faster loading) | [MANUAL Troubleshooting] [BYTES ENG_LANG.DLL DIALOG 999] | manual | none | todo | unknown |
| SET-22 | Audio: Swap left/right Channels | [BYTES ENG_LANG.DLL DIALOG 999] | strings | none | todo | unknown |
| SET-23 | Display: Enhanced Brightness | [MANUAL Display Options] [BYTES ENG_LANG.DLL DIALOG 666] | manual | none | todo | unknown |
| SET-24 | Display: App Menu | [MANUAL Display Options] [BYTES ENG_LANG.DLL DIALOG 666] | manual | none | todo | unknown |
| SET-25 | Display: Game Border | [MANUAL Display Options] [BYTES ENG_LANG.DLL DIALOG 666] [BYTES seg2:0xcb1] | manual | understood | todo | unknown |
| SET-26 | Display: Animated Ship Watches | [MANUAL Display Options] [BYTES ENG_LANG.DLL DIALOG 666] | manual | none | todo | unknown |
| SET-27 | Display: Always Ask for Save Name | [BYTES ENG_LANG.DLL DIALOG 666] | strings | none | todo | unknown |
| SET-28 | Display: Skip Sequences Skip None, Skip Some, Skip All | [MANUAL Game Settings] [BYTES ENG_LANG.DLL DIALOG 666] [BYTES ENG_LANG.DLL STRING 151] ids 2410–2412 | manual | none | todo | unknown |
| SET-29 | Joystick: Joystick Enabled | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] [BYTES ENG_LANG.DLL STRING 151] id 2404 | manual | none | todo | unknown |
| SET-30 | Joystick: Calibrate (upper left, button, lower right, button) | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] [BYTES ENG_LANG.DLL STRING 150] id 2399 [BYTES ENG_LANG.DLL STRING 151] ids 2400–2403 | manual | none | todo | unknown |
| SET-31 | Joystick: test area crosshair; button presses play the function's sound | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] | manual | none | todo | unknown |
| SET-32 | Joystick: 4 Buttons | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] | manual | none | todo | unknown |
| SET-33 | Joystick: Button 1–4 functions Fire Gun, Fire Weapon, Change Weapon, Turbo Thrust, Call Ambulance, New Ship Target, Cloak/Shield | [MANUAL Joystick Settings] [BYTES ENG_LANG.DLL DIALOG 975] [BYTES ENG_LANG.DLL STRING 152] ids 2420–2426 | manual | none | todo | unknown |

## INI: INI keys

Keys are in `INSPACE.INI` `[Inner Space]` unless the row names another file or section. A default is the value the demo build passed with its read in newgame-0001 (the run's bulk digest lists them). A control in parentheses is the dialog control the key name matches. The binding is [OPEN] until RE confirms it.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| INI-01 | `Path`: install directory; regenerated from the module path when missing | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg6:0x70a] | oracle | understood | done | demo |
| INI-02 | `LocalPath`: regenerated with Path | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg6:0x725] | oracle | understood | done | demo |
| INI-03 | `ShipPath`: ships directory (MASTER.BOD, MASTER.SHP) | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg14:0x3dea] | oracle | understood | done | demo |
| INI-04 | `SndPath`: sounds directory | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x152 seg9:0xba seg9:0x162] | oracle | understood | done | demo |
| INI-05 | `RacePath`: directory of the race records (.rac) | [MANUAL Race Records] [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg6:0x9c8] | oracle | understood | done | demo |
| INI-06 | `Dead`: regenerated as RETIRED | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg6:0x978] | oracle | understood | done | demo |
| INI-07 | `Games`: regenerated as GAMES | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg6:0x9a0] | oracle | understood | done | demo |
| INI-08 | `Language`: language code (ENG) for the _LANG, _FX and _HELP files | [ORACLE newgame-0001] [BYTES DGROUP:0x3a2] [BYTES seg10:0x668b] | oracle | located | done | demo |
| INI-09 | `IgnoreRes`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x1401] | oracle | understood | todo | demo |
| INI-10 | `Full`: full screen, default 1 | [ORACLE newgame-0001] [BYTES seg6:0x14] [BYTES seg6:0x180e] | oracle | understood | done | demo |
| INI-11 | `ShowLeft`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2b] [BYTES seg6:0x75] | oracle | understood | done | demo |
| INI-12 | `ShowTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x41] [BYTES seg6:0x75] | oracle | understood | done | demo |
| INI-13 | `ShowRight`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x57] [BYTES seg6:0x75] | oracle | understood | done | demo |
| INI-14 | `ShowBottom`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x6d] [BYTES seg6:0x75] | oracle | understood | done | demo |
| INI-15 | `IconWnd`: default 1 | [ORACLE newgame-0001] [BYTES seg6:0x112] [BYTES seg2:0x4f7] | oracle | understood | done | demo |
| INI-16 | `VScale`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x128] [BYTES seg2:0x4f7] | oracle | understood | done | demo |
| INI-17 | `SmWnd`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x13e] [BYTES seg2:0x4f7] | oracle | understood | wip | demo |
| INI-18 | `SScale`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x154] [BYTES seg2:0x4f7] | oracle | understood | wip | demo |
| INI-19 | `ShowLaunch`: default 2 | [ORACLE newgame-0001] [BYTES seg6:0x16a] | oracle | located | done | demo |
| INI-20 | `Menu`: (App Menu), default 0 | [ORACLE newgame-0001] [BYTES seg6:0x180] [BYTES seg2:0xd88] | oracle | understood | done | demo |
| INI-21 | `RadarLeft`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x196] | oracle | located | todo | demo |
| INI-22 | `RadarTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x1ac] | oracle | located | todo | demo |
| INI-23 | `WatchLeft`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x1c2] | oracle | located | todo | demo |
| INI-24 | `WatchTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x1d8] | oracle | located | todo | demo |
| INI-25 | `WatchRight`: default `WatchLeft` + 280 | [ORACLE newgame-0001] [BYTES seg6:0x1e8] | oracle | located | todo | demo |
| INI-26 | `IconLeft`: default screen width − 48 (976 at 1024 pixels) | [ORACLE newgame-0001] [BYTES seg6:0x205] | oracle | located | done | demo |
| INI-27 | `IconTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x245] | oracle | located | done | demo |
| INI-28 | `SmLeft`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x25b] | oracle | located | todo | demo |
| INI-29 | `SmTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x28e] | oracle | located | todo | demo |
| INI-30 | `HelpLeft`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2a4] | oracle | located | todo | demo |
| INI-31 | `HelpTop`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2ba] | oracle | located | todo | demo |
| INI-32 | `Aux`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2fb] | oracle | understood | todo | demo |
| INI-33 | `QuickIntro`: (Skip Sequences), default 0; 1 does not shorten the desk scene | [ORACLE newgame-0001] [BYTES seg6:0x318] | oracle | located | done | demo |
| INI-34 | `Rate`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x32e] | oracle | located | todo | demo |
| INI-35 | `OnTop`: default 1 | [ORACLE newgame-0001] [BYTES seg2:0x101d] | oracle | located | done | demo |
| INI-36 | `SoundFX`: (Sound FX), default 1 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x22e5] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-37 | `VoiceFX`: (Voice Effects), default 1 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x22fb] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-38 | `Music`: (Music Soundtrack), default 1 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x2311] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-39 | `SoundVolume`: (Master Volume), default 100 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x2327] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-40 | `FXMusic`: (Effects vs. Music), default 50 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x233d] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-41 | `StereoEffect`: (Stereo Effect), default 2 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x2353] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-42 | `PurgeSound`: (Keep Sounds in Memory), default 1 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x2369] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-43 | `StereoSwap`: (Swap left/right Channels), default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x237f] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-44 | `JoyStick`: (Joystick Enabled), default 0 | [ORACLE newgame-0001] [BYTES seg6:0xc4a] | oracle | located | wip | demo |
| INI-45 | `4Btns`: (4 Buttons), default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x23b1] | oracle | located | todo | demo |
| INI-46 | `JMinX`: joystick calibration, default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x23c7] | oracle | located | todo | demo |
| INI-47 | `JMinY`: joystick calibration, default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x23dd] | oracle | located | todo | demo |
| INI-48 | `JRangeX`: joystick calibration, default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x23f3] | oracle | located | todo | demo |
| INI-49 | `JRangeY`: joystick calibration, default 0 | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg9:0x2409] | oracle | located | todo | demo |
| INI-50 | `JBtn0`: (Button 1 function), default 0 | [ORACLE newgame-0001] [BYTES seg6:0xbeb] | oracle | located | wip | demo |
| INI-51 | `JBtn1`: (Button 2 function), default 1 | [ORACLE newgame-0001] [BYTES seg6:0xbeb] | oracle | located | wip | demo |
| INI-52 | `JBtn2`: (Button 3 function), default 2 | [ORACLE newgame-0001] [BYTES seg6:0xbeb] | oracle | located | wip | demo |
| INI-53 | `JBtn3`: (Button 4 function), default 3 | [ORACLE newgame-0001] [BYTES seg6:0xbeb] | oracle | located | wip | demo |
| INI-54 | `SoundSystem`: (sound system), default -1; regenerated as 0 | [ORACLE smoke-0001] [ORACLE newgame-0001] [ORACLE sound-0002] [BYTES ISPACE.DLL seg9:0x2538 seg9:0x2569] [BYTES ISPACE.DLL seg9:0x22ca] | oracle | understood | done | demo |
| INI-55 | `Enhance`: (Enhanced Graphics), default 1 | [ORACLE newgame-0001] [BYTES seg6:0xc8c] | oracle | located | wip | demo |
| INI-56 | `Detail`: (Play Detail), default 3 | [ORACLE newgame-0001] [BYTES seg6:0xc76] [BYTES INSTALL.EXE seg2:0x2b53] | oracle | understood | done | demo |
| INI-57 | `Quick`: (Quickload), default 0 (INSPACE, Factory), 1 (ISPACE.DLL) | [ORACLE newgame-0001] [BYTES seg6:0xc60] | oracle | located | done | demo |
| INI-58 | `Calibrate`: speed measure rewritten 1.5 s after each launch; guides the detail level | [MANUAL Optimizing for Your Computer] [ORACLE newgame-0001] [ORACLE smoke-0001] [BYTES seg6:0xa6c] | oracle | understood | done | demo |
| INI-59 | `GameSpeed`: default 20000 | [ORACLE newgame-0001] [BYTES seg6:0xb5c] | oracle | located | todo | demo |
| INI-60 | `FrameRateSet`: (Play Speed), default 36 | [ORACLE newgame-0001] [BYTES seg6:0xb7d] | oracle | understood | done | demo |
| INI-61 | `MixChannels`: (Mix Channels), default 1 (INSPACE), 4 (ISPACE.DLL) | [ORACLE newgame-0001] [ORACLE sound-0002] [BYTES seg6:0xc9c] [BYTES ISPACE.DLL seg9:0x22ca seg9:0x2fdf] | oracle | understood | verified | demo |
| INI-62 | `BadVideo`: default 1 | [ORACLE newgame-0001] [BYTES seg6:0xcda] | oracle | located | todo | demo |
| INI-63 | `Complex`: default 0 (INSPACE), 2 (ISPACE.DLL) | [ORACLE newgame-0001] [BYTES seg6:0x1204] [BYTES INSTALL.EXE seg2:0x34a6] | oracle | understood | done | demo |
| INI-64 | `Braking`: (Ship Auto Braking), default 0 | [ORACLE newgame-0001] [BYTES seg6:0xcf4] [BYTES INSTALL.EXE seg2:0x34a6] | oracle | understood | done | demo |
| INI-65 | `ShipAnim`: (Animated Ship Watches), default 1 | [ORACLE newgame-0001] [BYTES seg6:0xd0a] | oracle | located | todo | demo |
| INI-66 | `Border`: (Game Border), default 1 | [ORACLE newgame-0001] [BYTES seg6:0xd20] [BYTES seg2:0xcb1] | oracle | understood | done | demo |
| INI-67 | `Bright`: (Enhanced Brightness), default 0 | [ORACLE newgame-0001] [BYTES seg6:0xe88] | oracle | located | done | demo |
| INI-68 | `Size`: default 1; New Game OK writes it | [ORACLE newgame-0001] [BYTES seg6:0xaf8] [BYTES seg10:0x9a5f] [ORACLE m2-accept-0001] [BYTES seg6:0x95e8] | oracle | understood | verified | demo |
| INI-69 | `SetSize`: default 1; New Game OK writes it | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg10:0x1ff7] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-70 | `Accept`: (I Accept), default 0 | [ORACLE newgame-0001] [BYTES seg11:0x7a28] | oracle | located | done | demo |
| INI-71 | `Restore`: Restore Game choice; OK writes " NEW GAME" with a leading space | [ORACLE newgame-0001] [BYTES seg6:0x9396] [ORACLE m2-accept-0001] [BYTES seg6:0x8906 seg6:0x8911] | oracle | verified | verified | demo |
| INI-72 | `Drive`: (DRIVE), default C | [ORACLE newgame-0001] [BYTES seg10:0x8525] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-73 | `ThePlayer`: (PILOT), default "" (INSPACE), AutoPilot (ISPACE.DLL) | [ORACLE newgame-0001] [BYTES seg10:0x8c] | oracle | located | done | demo |
| INI-74 | `MainShip`: (SHIP), default EAGLE; regenerated as TRANSFORMER | [ORACLE smoke-0001] [ORACLE newgame-0001] [BYTES seg14:0x23bf] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-75 | `PlayMode`: (PLAY), default 0 | [ORACLE newgame-0001] [BYTES seg10:0x8478] [ORACLE m2-accept-0001] [BYTES seg11:0x6d6c seg6:0x972d] | oracle | verified | verified | demo |
| INI-76 | `Breakfast`: default 800 | [MANUAL Special Times of Day] [ORACLE newgame-0001] [BYTES seg10:0x96df] | oracle | located | done | demo |
| INI-77 | `Coffee`: default 1000 | [MANUAL Special Times of Day] [ORACLE newgame-0001] [BYTES seg10:0x970b] | oracle | located | done | demo |
| INI-78 | `Lunch`: default 1200 | [MANUAL Special Times of Day] [ORACLE newgame-0001] [BYTES seg10:0x96b2] | oracle | located | done | demo |
| INI-79 | `Tea`: default 1530 | [MANUAL Special Times of Day] [ORACLE newgame-0001] [BYTES seg10:0x9737] | oracle | located | done | demo |
| INI-80 | `NavLeft`: Navigation window, default 30 | [ORACLE newgame-0001] [BYTES seg6:0x1cb6] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-81 | `NavTop`: default 30 | [ORACLE newgame-0001] [BYTES seg6:0x1ccc] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-82 | `NavRight`: default 560 | [ORACLE newgame-0001] [BYTES seg6:0x1ce3] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-83 | `NavBottom`: default 350 | [ORACLE newgame-0001] [BYTES seg6:0x1cfa] [ORACLE m2-accept-0001] | oracle | located | verified | demo |
| INI-84 | `Racers`: (RACE competitors), default 1 | [ORACLE newgame-0001] [BYTES seg6:0x2773] | oracle | located | done | demo |
| INI-85 | `RaceDiff`: (RACE difficulty), default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2930] | oracle | located | done | demo |
| INI-86 | `RaceLaps`: (RACE laps), default 1 | [ORACLE newgame-0001] [BYTES seg6:0x2aee] | oracle | located | done | demo |
| INI-87 | `RaceOpp`: (RACE speed), default 2 | [ORACLE newgame-0001] [BYTES seg6:0x2c3a] | oracle | located | done | demo |
| INI-88 | `Duelers`: (DUEL opponents) | [BYTES DGROUP:0xdaa] [BYTES seg6:0x2851] | strings | located | done | unknown |
| INI-89 | `DuelDiff`: (DUEL difficulty), default 0 | [ORACLE newgame-0001] [BYTES seg6:0x2a0f] | oracle | located | done | demo |
| INI-90 | `DuelOpp`: (DUEL toughness), default 2 | [ORACLE newgame-0001] [BYTES seg6:0x2d7f] | oracle | located | done | demo |
| INI-91 | `Tree`: default 0 | [ORACLE newgame-0001] [BYTES seg6:0x37ef] | oracle | located | done | demo |
| INI-92 | `SavePrompt`: (Always Ask for Save Name) | [BYTES DGROUP:0x865] [BYTES ISPACE.DLL DGROUP:0x9dd] [BYTES seg10:0x85a5] [BYTES seg10:0x8585 seg10:0x85a5] | code | verified | done | unknown |
| INI-93 | `PlusCount` | [BYTES DGROUP:0x879] [BYTES seg10:0x880e] | strings | located | done | unknown |
| INI-94 | `StratAsk` | [BYTES DGROUP:0x915] [BYTES ISPACE.DLL DGROUP:0x3c0] [BYTES seg10:0xa988] | strings | located | done | unknown |
| INI-95 | `DemoType`: (Demo Options mode) | [BYTES DGROUP:0x121e] [BYTES ISPACE.DLL DGROUP:0x41c] [BYTES seg15:0x5aa6] | strings | located | wip | unknown |
| INI-96 | `Ship1`: (SHIP #1) | [BYTES DGROUP:0x11ae] [BYTES ISPACE.DLL DGROUP:0x445] [BYTES seg14:0x236c] | strings | located | todo | unknown |
| INI-97 | `Ship2`: (SHIP #2) | [BYTES DGROUP:0x11b5] [BYTES ISPACE.DLL DGROUP:0x44c] [BYTES seg14:0x239c] | strings | located | todo | unknown |
| INI-98 | `Track`: (Demo Options track) | [BYTES DGROUP:0xe99] [BYTES ISPACE.DLL DGROUP:0x426] [BYTES seg6:0x3c8a] | strings | located | wip | unknown |
| INI-99 | `DRacers`: (Demo Options racers) | [BYTES DGROUP:0xe34] [BYTES ISPACE.DLL DGROUP:0x434] [BYTES seg6:0x3208] | strings | located | wip | unknown |
| INI-100 | `DDiff`: (Demo Options difficulty) | [BYTES DGROUP:0xe3c] [BYTES ISPACE.DLL DGROUP:0x42c] [BYTES seg6:0x3262] | strings | located | wip | unknown |
| INI-101 | `DLaps`: (Demo Options laps) | [BYTES DGROUP:0xe42] [BYTES ISPACE.DLL DGROUP:0x43e] [BYTES seg6:0x327e] | strings | located | wip | unknown |
| INI-102 | `DScale`: (Demo Options Zoom:) | [BYTES DGROUP:0x9ab] [BYTES ISPACE.DLL DGROUP:0x3fb] [BYTES seg9:0x236b] | strings | located | todo | unknown |
| INI-103 | `AllowSound`: 1 forces audio on cards that misreport themselves | [MANUAL Troubleshooting] [BYTES ISPACE.DLL DGROUP:0x95b] [BYTES ISPACE.DLL seg9:0x2444] | manual | located | todo | unknown |
| INI-104 | `ForceVol` | [BYTES ISPACE.DLL DGROUP:0x828] [BYTES ISPACE.DLL seg9:0xbde] | code | understood | todo | unknown |
| INI-105 | `SaverVolume`: (screen saver Audio Volume) | [BYTES ISPACE.DLL DGROUP:0x788] [BYTES INSPACE.SCR seg2:0x54] [BYTES INRUN.AD seg2:0x10a] [BYTES ISPACE.DLL seg9:0x6e] | strings | located | todo | unknown |
| INI-106 | `Play`: (Allow Game Play) read by INSPACE.SCR; section [OPEN] | [BYTES INSPACE.SCR seg2:0x9a] | strings | none | todo | unknown |
| INI-107 | `WIN.INI [Inner Space] CDDrive`: CD drive letter | [ORACLE newgame-0001] [BYTES DGROUP:0x88e] [BYTES seg10:0x88db] | oracle | located | todo | demo |
| INI-108 | `SYSTEM.INI [386Enh] vidsp`: default 0; purpose [OPEN] | [ORACLE newgame-0001] [BYTES seg10:0x8a26] | oracle | located | todo | demo |
| INI-109 | `SYSTEM.INI [386Enh] 32BitSP`: default 0; purpose [OPEN] | [ORACLE newgame-0001] [BYTES seg10:0x8a3f] | oracle | located | todo | demo |
| INI-110 | `SYSTEM.INI [386Enh] XCal123`: purpose [OPEN] | [BYTES ISPACE.DLL DGROUP:0x5c6] [BYTES ISPACE.DLL seg10:0x5bf7] | strings | located | todo | unknown |
| INI-111 | `WIN.INI [windows] PDev`: default 0; purpose [OPEN] | [ORACLE newgame-0001] [BYTES seg10:0x8a52] | oracle | located | todo | demo |
| INI-112 | `SYSTEM.INI [Boot.description] display.drv`: video card name | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg8:0x5cd5] | oracle | located | done | demo |
| INI-113 | `SYSTEM.INI [drivers] Wave`: wave driver | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg8:0x5d30] | oracle | located | done | demo |
| INI-114 | `CONTROL.INI [drivers.desc]`: sound card description | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg8:0x5d6b] | oracle | located | done | demo |
| INI-115 | `PROTOCOL.INI [network.setup] netcard`: network card | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg8:0x5e51] | oracle | located | done | demo |
| INI-116 | `NETWORK.INF [netcard]`: network card | [ORACLE newgame-0001] [BYTES ISPACE.DLL seg8:0x5eb2] | oracle | located | done | demo |
| INI-117 | `[Teams] Team1`: team name, AVENGERS in the shipped INI | [ORACLE newgame-0001] [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | oracle | located | wip | demo |
| INI-118 | `[Teams] Team2`: PREDATORS | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-119 | `[Teams] Team3`: FUZZY ONES | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-120 | `[Teams] Team4`: PIRATES | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-121 | `[Teams] Team5`: KNIGHTS | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-122 | `[Teams] Team6`: SPEED DEMONS | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-123 | `[Teams] Team7`: RENEGADES | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-124 | `[Teams] Team8`: ENFORCERS | [BYTES INSPACE.INI] [BYTES seg13:0x21cf] | strings | located | wip | unknown |
| INI-125 | `[Ship Factory] Ship`: Factory's current ship, DRAGON in the shipped INI | [BYTES INSPACE.INI] [BYTES FACTORY.EXE DGROUP:0xc1] [BYTES FACTORY.EXE seg2:0x5a3] | strings | located | todo | registered |
| INI-126 | `BitmapEditor`: Enhanced Factory bitmap editor path, default PBRUSH | [MANUAL Editing Ship Bitmaps] [BYTES theworks/FACTORY.EXE DGROUP:0xcf] [BYTES theworks/FACTORY.EXE seg2:0x1255] | manual | located | todo | registered |
| INI-127 | `ShowLeft`: Ship Factory window, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x106] [BYTES FACTORY.EXE seg4:0x18] | strings | located | todo | registered |
| INI-128 | `ShowTop`: Ship Factory window, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x10f] [BYTES FACTORY.EXE seg4:0x2e] | strings | located | todo | registered |
| INI-129 | `BodyLeft`: Factory body window, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x117] [BYTES FACTORY.EXE seg4:0x86] | strings | located | todo | registered |
| INI-130 | `BodyTop`: section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x120] [BYTES FACTORY.EXE seg4:0x9c] | strings | located | todo | registered |
| INI-131 | `ShowTeam`: Factory, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x128] [BYTES FACTORY.EXE seg4:0xf4] | strings | located | todo | registered |
| INI-132 | `BehavLeft`: Factory Behaviour window, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x131] [BYTES FACTORY.EXE seg4:0x10a] | strings | located | todo | registered |
| INI-133 | `BehavTop`: section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x13b] [BYTES FACTORY.EXE seg4:0x120] | strings | located | todo | registered |
| INI-134 | `HandLeft`: Factory Handling window, section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x144] [BYTES FACTORY.EXE seg4:0x178] | strings | located | todo | registered |
| INI-135 | `HandTop`: section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x14d] [BYTES FACTORY.EXE seg4:0x18e] | strings | located | todo | registered |
| INI-136 | `FrameShow`: (Factory menu Frame Rate), section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x155] [BYTES FACTORY.EXE seg4:0x1fc] | strings | located | todo | registered |
| INI-137 | `RotateBigShip`: (Factory menu Rotate Big Ships), section [Ship Factory] | [BYTES FACTORY.EXE DGROUP:0x15f] [BYTES FACTORY.EXE seg4:0x237] | strings | located | todo | registered |
| INI-138 | `CONTROL.INI PWProtected`: screen-saver password protection; section ScreenSaver.Inner Space or ScreenSaver [OPEN] | [BYTES INSPACE.SCR STRING 63] | strings | none | todo | unknown |
| INI-139 | `CONTROL.INI Password`: screen-saver password; section [OPEN] | [BYTES INSPACE.SCR STRING 63] | strings | none | todo | unknown |
| INI-140 | Unnamed reads in newgame-0001: an empty key after Racers, `Th`, and byte 0x1d [OPEN] | [ORACLE newgame-0001] | oracle | none | todo | demo |
| INI-141 | WAVEMIX.INI: WaveMix 1.70 settings (ShowDevices, WaveOutDevice, Remix, GoodWavePos, WaveBlocks, SamplesPerSec, per-device sections) | [BYTES WAVEMIX.INI] | strings | none | todo | unknown |
| INI-142 | INSTALL.INI: installer manifest ([Vers] V=12908, [Dirs], numbered file groups, [Temp]) | [BYTES INSTALL.INI] | strings | none | todo | unknown |
| INI-143 | The Restore Game dialog loads LocalPath\GAMES\<name>.sav and ignores the Games key | [BYTES ISPACE.DLL seg10:0x1b37] [ORACLE core-0003] | oracle | understood | done | unknown |

## SND: Sound and music

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| SND-01 | Sound effects: 46 WAVs in SND_FX.DLL | [MANUAL Game Settings] [BYTES SND_FX.DLL 100] [BYTES ISPACE.DLL seg9:0xc42] [BYTES ISPACE.DLL seg9:0x2660 seg9:0x2774] | manual | verified | verified | demo |
| SND-02 | Voice effects: 32 WAVs in the language voice DLL (eng_fx.dll) | [MANUAL Game Settings] [BYTES eng_fx.dll 100] [BYTES ISPACE.DLL DGROUP:0x7ea] [BYTES ISPACE.DLL seg9:0x2660 seg9:0x2780] | manual | verified | verified | demo |
| SND-03 | WaveMix mixing over 1–8 channels; 1 channel plays without the wavemixer | [MANUAL Game Settings] [MANUAL Troubleshooting] [BYTES ISPACE.DLL seg9:0x362e] [BYTES ISPACE.DLL seg9:0x4e0 seg9:0x11f4] | manual | verified | verified | demo |
| SND-04 | Dynamic sound: volume by distance | [MANUAL Game Settings] [BYTES ISPACE.DLL seg9:0x76c] | manual | verified | done | unknown |
| SND-05 | 3D Dynamic sound: left/right placement | [MANUAL Game Settings] [BYTES ISPACE.DLL seg9:0x76c] | manual | verified | done | unknown |
| SND-06 | MIDI music main, race, anthem, demon (.mid) through the MCI sequencer | [MANUAL Game Settings] [BYTES ISPACE.DLL DGROUP:0xae4] [BYTES ISPACE.DLL DGROUP:0xaef] [BYTES ISPACE.DLL seg9:0x3906] [BYTES ISPACE.DLL seg9:0x3906 seg9:0x37ea] | manual | verified | verified | demo |
| SND-07 | "Midi Mapper is not available. Continue?" | [BYTES ENG_LANG.DLL STRING 139] id 2219 [BYTES ISPACE.DLL seg9:0x3890] | strings | verified | done | unknown |
| SND-08 | No sound card: silent; PC-speaker drivers refused | [MANUAL Game Settings] [MANUAL Troubleshooting] [BYTES ISPACE.DLL seg9:0x22ca] [ORACLE sound-0002] | manual | verified | done | demo |
| SND-09 | Compressed and uncompressed sound sets | [MANUAL Troubleshooting] [BYTES ENG_LANG.DLL STRING 145] id 2314 [BYTES ISPACE.DLL seg9:0x2f30] | code | verified | done | unknown |
| SND-10 | Ship hit sounds CLUNK .. SHATTER; custom WAVs from the SOUNDS directory | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL STRING 39] ids 610–623 [BYTES ENG_LANG.DLL STRING 40] id 624 [BYTES ISPACE.DLL seg9:0xc42] | manual | understood | wip | registered |
| SND-11 | Focus change: while sound is on, when another task's window becomes active the effects stop, music pauses and the system MIDI and wave volumes are restored; back in the game's task (not iconic) the game volumes and music return (ISPACE ordinal 7 commands 3 and 4) | [BYTES ISPACE.DLL seg9:0xaf2] [BYTES seg2:0x12e7] | code | verified | done | unknown |
| SND-12 | Effects volume (ISPACE.DLL DGROUP:0x6a0) = SoundVolume/SaverVolume (ISPACE.DLL DGROUP:0x69e) while FXMusic (ISPACE.DLL DGROUP:0x6a2) is at most 50, and that × 2 × (100 − FXMusic)/100 above 50; while it is 0, ordinal 9 plays no effect except ids 0x68, 0x6f, 0x70 and 0x75 | [BYTES ISPACE.DLL seg9:0xa9e] | code | verified | done | unknown |
| SND-13 | Effect hold: most effects play only once the busy-until time set by the previous effect has passed; ordinal 9 adds a per-id hold when its q argument is non-zero (900 ms for ids 0x26, 0x2d, 0x2f); ids 0x68, 0x6f, 0x70, 0x75 skip the check; ids 0x69 and 0x6e clear it; some ids pick one of three variants with ISPACE.DLL's rand() | [BYTES ISPACE.DLL seg9:0xc42] | code | verified | verified | demo |

## FAC: Ship Factory

FACTORY.EXE 1.29.02 ships with the full game. The THEWORKS FACTORY.EXE 1.49.00 is the Enhanced Ship Factory of the Ship Builder's Kit. The Factory's dialogs and menu live in ENG_LANG.DLL.

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| FAC-01 | Ship Factory program, full version only | [MANUAL Ship Factory] [MANUAL Why Register Inner Space?] | manual | none | todo | registered |
| FAC-02 | Enhanced Ship Factory (Ship Builder's Kit add-on) | [MANUAL Ship Factory] [MANUAL Sharing Custom Ships With Others] | manual | none | todo | registered |
| FAC-03 | Figure-eight flag course showing each ship's handling | [MANUAL Ship Factory] | manual | none | todo | registered |
| FAC-04 | Ship list; built-in ships cannot be altered | [MANUAL Customizing Ships] | manual | none | todo | registered |
| FAC-05 | New: copy the current ship under a variant name | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL MENU 110] | manual | none | todo | registered |
| FAC-06 | Delete ship, with confirmation | [BYTES ENG_LANG.DLL MENU 110] [BYTES ENG_LANG.DLL STRING 12] id 185 | strings | none | todo | registered |
| FAC-07 | Name and Creator fields | [BYTES ENG_LANG.DLL STRING 144] id 2291 [BYTES ENG_LANG.DLL STRING 144] id 2292 | strings | none | todo | registered |
| FAC-08 | Paint and Trim colours (CHROME .. BROWN), Thrust RED or BLUE (shots follow it); colour morph at 256 colours | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL STRING 17] ids 270–271 [BYTES ENG_LANG.DLL STRING 18] ids 272–287 [BYTES ENG_LANG.DLL STRING 144] ids 2295–2300 | manual | none | todo | registered |
| FAC-09 | Sound list with custom WAVs | [MANUAL Customizing Ships] [BYTES FACTORY.EXE seg2:0xcae] | manual | located | todo | registered |
| FAC-10 | Ship Handling dialog (#008b): Armor, Thruster, Fuel Tank; Captures Icons, Repair System, Cloak; text overview | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL DIALOG 139] [BYTES FACTORY.EXE seg5:0x39ea] | manual | located | todo | registered |
| FAC-11 | Ship Behaviour dialog (#00a9): Team, Initial Weapon, To Friends, To Enemies | [MANUAL Customizing Ships] [BYTES ENG_LANG.DLL DIALOG 169] [BYTES FACTORY.EXE seg5:0x2808] | manual | located | todo | registered |
| FAC-12 | Weapons rated by ambulance cost in the Behaviour dialog | [MANUAL Customizing Ships] | manual | none | todo | registered |
| FAC-13 | Ship Body Setup: &BODY:, &THRUST POS:, &FUSELAGE, X and Y scrollbars | [BYTES ENG_LANG.DLL STRING 143] ids 2283–2287 | strings | none | todo | registered |
| FAC-14 | Import Ship Body dialog (#012c): Name, Body Thrust, Pull-off Wings, Shield, Thrust Behind Ship, *.DIB list | [MANUAL Editing Ship Bitmaps] [BYTES ENG_LANG.DLL DIALOG 300] [BYTES FACTORY.EXE seg5:0x1f8e] | manual | located | todo | registered |
| FAC-15 | Enhanced Import Ship Body dialog (#03c3): adds Multi-frames Looping or Flapping | [MANUAL Editing Ship Bitmaps] [BYTES theworks/FACTORY.EXE DIALOG 963] | manual | none | todo | registered |
| FAC-16 | Bitmap checks: 16 colours, no RLE, square frames, 17–45 pixels high, at most 4 frames | [MANUAL Editing Ship Bitmaps] [BYTES ENG_LANG.DLL STRING 152] ids 2427–2431 [BYTES ENG_LANG.DLL STRING 153] id 2432 | manual | none | todo | registered |
| FAC-17 | Multi-frame ships: transforming (shield) and body-thrusting (Looping 1,2,3,4; Flapping 1,2,3,4,3,2) | [MANUAL Editing Ship Bitmaps] | manual | none | todo | registered |
| FAC-18 | Custom palette (10 body + 5 trim shades + black) allows recolouring | [MANUAL Editing Ship Bitmaps] | manual | none | todo | registered |
| FAC-19 | 256-colour rendering: custom palette, 30 grey shades, smooth 1/2x and 2x rescale (1998 file) | [MANUAL Ship Factory] | manual | none | todo | unknown |
| FAC-20 | Export to .SDI (Enhanced) | [MANUAL Sharing Custom Ships With Others] [BYTES theworks/FACTORY.EXE STRING 160] | manual | none | todo | registered |
| FAC-21 | Import from .DIB with optional .SDI (Enhanced) | [MANUAL Sharing Custom Ships With Others] [BYTES theworks/FACTORY.EXE STRING 160] | manual | none | todo | registered |
| FAC-22 | Edit.. opens the ship bitmap in the BitmapEditor program (Enhanced) | [MANUAL Editing Ship Bitmaps] [BYTES theworks/FACTORY.EXE DGROUP:0xcf] [BYTES theworks/FACTORY.EXE seg2:0x1255] | manual | located | todo | registered |
| FAC-23 | Factory menu: Options.., Frame Rate, Rotate Big Ships, Exit | [BYTES ENG_LANG.DLL MENU 110] | strings | none | todo | registered |
| FAC-24 | Ship menu: New, Import.., Export.., Delete, Handling.., Behaviour..; Body menu: Body.., Edit.. | [BYTES ENG_LANG.DLL MENU 110] | strings | none | todo | registered |
| FAC-25 | Help menu: General Help, Using Ship Factory, About; Enhanced lists the four Factory topics | [BYTES ENG_LANG.DLL MENU 110] [BYTES theworks/FACTORY.EXE MENU 110] | strings | none | todo | registered |
| FAC-26 | Custom ships fly in the game as player and computer ships | [MANUAL Customizing Ships] [MANUAL Ship Factory] [BYTES seg14:0x1b84] | manual | located | todo | registered |
| FAC-27 | Missing-body and duplicate-body handling | [BYTES ENG_LANG.DLL STRING 38] ids 600–602 [BYTES ENG_LANG.DLL STRING 12] id 181 [BYTES ENG_LANG.DLL STRING 12] id 182 | strings | none | todo | registered |
| FAC-28 | Gender option (&Male, &Female) | [BYTES FACTORY.EXE DGROUP:0x9c] [BYTES FACTORY.EXE seg2:0x4c] | code | understood | todo | registered |
| FAC-29 | Factory single instance, memory and timer errors | [BYTES ENG_LANG.DLL STRING 144] id 2288 [BYTES ENG_LANG.DLL STRING 144] id 2289 | strings | none | todo | registered |

## SCR: Screen savers

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| SCR-01 | Windows screen saver INSPACE.SCR with Setup dialog (#07d3) | [MANUAL Screen Savers] [BYTES INSPACE.SCR DIALOG 2003] | manual | none | todo | unknown |
| SCR-02 | After Dark module INRUN.AD ("Inner Space (tm) Starter") | [MANUAL Screen Savers] [BYTES INRUN.AD 2000 10] | manual | none | todo | unknown |
| SCR-03 | Allow Game Play: play when it comes up, else a demo that wakes on input | [MANUAL Screen Savers] | manual | none | todo | unknown |
| SCR-04 | Audio Volume scrollbar | [BYTES INSPACE.SCR DIALOG 2003] | strings | none | todo | unknown |
| SCR-05 | Demo Options dialog (#01b0): Random Demo, Game Demo, Race, 2 Ship Battle, SHIP #1, SHIP #2, Racing group, Zoom | [MANUAL Screen Savers] [BYTES ENG_LANG.DLL DIALOG 432] [BYTES ISPACE.DLL seg10:0x3346] | manual | located | todo | unknown |
| SCR-06 | Continuing demo with Ship #1; a new Ship #1 starts a new demo game | [MANUAL Screen Savers] | manual | none | todo | unknown |
| SCR-07 | Race demo with 1–4 ships; '.Random' Ship #2 and Ships #3–4 comparable to Ship #1 | [MANUAL Screen Savers] [BYTES ISPACE.DLL DGROUP:0x402] | manual | none | todo | unknown |
| SCR-08 | Battle demo: Ship #1 against Ship #2 in Dodge City | [MANUAL Screen Savers] | manual | none | todo | unknown |
| SCR-09 | Wake-up delay while loading graphics or on the Navigation window | [MANUAL Screen Savers] | manual | none | todo | unknown |
| SCR-10 | With game play allowed, the game must be exited normally | [MANUAL Screen Savers] | manual | none | todo | unknown |
| SCR-11 | Screen-saver password dialogs (Change Password, password prompt, incorrect password) | [BYTES INSPACE.SCR DIALOG 2000] | strings | none | todo | unknown |
| SCR-12 | INRUN.AD option records: Allow Game Play, Condition:, Configure.., Sound: | [BYTES INRUN.AD 1000] | strings | none | todo | unknown |
| SCR-13 | Refuses to start when the game is already running | [BYTES INRUN.AD seg2:0xc2] | strings | none | todo | unknown |
| SCR-14 | INSPACE.EXE, PLAY and DEMO strings in both saver modules, DEMO and PLAY in INSPACE.EXE; how the saver starts the game is [OPEN] | [BYTES INSPACE.SCR seg2:0x90] [BYTES INRUN.AD seg2:0xb6] [BYTES DGROUP:0x57b] [BYTES seg6:0x1c0c] | strings | located | todo | unknown |
| SCR-15 | Started with command line DEMO or PLAY, the game sets DGROUP:0x90f8 and posts private message 0x9f0 or 0x9fa; while DGROUP:0x8e5e is also set, input more than 4 s after start destroys the main window and earlier input is dropped | [BYTES seg6:0x1c0c] [BYTES seg2:0x70e] | code | understood | todo | unknown |

## MODE: Modes, demo, sessions and times of day

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| MODE-01 | Action mode (default): the player flies | [MANUAL Dealing With Other Ships] [BYTES ENG_LANG.DLL STRING 74] id 1170 [BYTES seg11:0x6d6c seg11:0x4dba seg11:0x6f6e] | manual | verified | done | unknown |
| MODE-02 | Strategy (Command) mode: the ship carries out commands; PLAY ACTION/COMMAND in New Game | [MANUAL Dealing With Other Ships] [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 74] id 1171 [BYTES ENG_LANG.DLL STRING 147] id 2345 [BYTES seg9:0x6fb9] [ORACLE strategy-0001] | oracle | verified | done | demo |
| MODE-03 | Command-mode explanation and confirmation prompt: a Yes/No box at F12 while the INI StratAsk is 0 or 1, and at New Game with PLAY COMMAND while it is 0 or 10 | [BYTES ENG_LANG.DLL STRING 179] ids 2850–2853 [BYTES seg10:0xa96c] [BYTES ISPACE.DLL seg10:0x250c] [ORACLE strategy-0001] | oracle | verified | verified | unknown |
| MODE-04 | Demo: after the intro the computer pilot plays and narrates for a few minutes, then the intro returns | [MANUAL QuickStart] [BYTES seg7:0x62b] [BYTES seg11:0x6d1e seg11:0x6fa2 seg6:0x972d] | manual | understood | todo | unknown |
| MODE-05 | Demo pilot continues DEMOGAME each run | [MANUAL QuickStart] [MANUAL High Scores] [BYTES seg6:0x930a] [BYTES seg15:0x5a8e] [BYTES seg6:0x8973 seg6:0x9383] | manual | verified | todo | unknown |
| MODE-06 | Special time Breakfast (8:00–8:30): juice and croissants replace fuel tanks | [MANUAL Special Times of Day] [BYTES ENG_LANG.DLL 5000 183] [BYTES ENG_LANG.DLL STRING 16] id 241 [BYTES ENG_LANG.DLL STRING 16] id 242 | manual | none | todo | unknown |
| MODE-07 | Special time Coffee: coffee replaces fuel tanks | [MANUAL Special Times of Day] [BYTES ENG_LANG.DLL 5000 181] [BYTES ENG_LANG.DLL STRING 15] id 235 | manual | none | todo | unknown |
| MODE-08 | Special time Lunch: sandwiches and french fries; "PREPARE TO LUNCH" | [MANUAL Special Times of Day] [BYTES ENG_LANG.DLL 5000 180] [BYTES ENG_LANG.DLL STRING 15] id 237 [BYTES ENG_LANG.DLL STRING 190] id 3030 | manual | none | todo | unknown |
| MODE-09 | Special time Tea: tea replaces fuel tanks | [MANUAL Special Times of Day] [BYTES ENG_LANG.DLL 5000 182] [BYTES ENG_LANG.DLL STRING 15] id 236 | manual | none | todo | unknown |
| MODE-10 | Special times configurable in INSPACE.INI | [MANUAL Special Times of Day] [ORACLE newgame-0001] [BYTES seg10:0x96b2] | oracle | located | todo | demo |
| MODE-11 | Weekday and time-of-day greeting from the host clock | [ORACLE newgame-0001] [BYTES ENG_LANG.DLL STRING 37] ids 590–591 [BYTES ENG_LANG.DLL STRING 38] ids 592–598 [BYTES ENG_LANG.DLL STRING 40] id 639 [BYTES ENG_LANG.DLL STRING 41] ids 640–642 [BYTES seg15:0x5338] | oracle | understood | todo | demo |
| MODE-12 | Difficulty effects: Gentle less violent with fewer objects | [MANUAL Game Settings] | manual | none | todo | unknown |
| MODE-13 | New game flow: Restore Game, NEW GAME, New Game dialog, launch, Navigation | [MANUAL QuickStart] [ORACLE newgame-0001] [BYTES ISPACE.DLL seg10:0x42c6] [BYTES seg6:0x368c] | oracle | understood | todo | demo |
| MODE-14 | Save game, named | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 146] id 2324 [BYTES seg6:0x885c] [BYTES seg10:0x8568 seg6:0x885c seg6:0x99b6 seg6:0x8eea seg6:0x9e66] [ORACLE wave-0001] [ORACLE core-0003] | oracle | verified | done | registered |
| MODE-15 | Restore game | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 146] id 2325 [ORACLE newgame-0001] [BYTES seg6:0x930a] [BYTES seg11:0x7a82] [BYTES seg6:0x930a seg6:0x944b seg6:0x9487 seg6:0x986d seg6:0x98bb seg14:0x455c] [ORACLE core-0003] | oracle | verified | done | registered |
| MODE-16 | LASTGAME written at the end of a wave while the player's ship is alive and the wave counter is above 0; the demo pilot writes DEMOGAME; the trial writes nothing | [MANUAL High Scores] [BYTES seg6:0x885c] [BYTES seg9:0x31f0 seg9:0x6d85] [ORACLE core-0003] | oracle | verified | verified | unknown |
| MODE-17 | Save files: .sav in LocalPath + Games, .ded and .don in LocalPath + Dead, race records .rac in RacePath | [ORACLE newgame-0001] [BYTES DGROUP:0xcaf] [BYTES DGROUP:0xfde] [BYTES seg6:0x885c] [BYTES seg6:0x7042 seg6:0x8993 seg6:0x8a75] [ORACLE core-0003] | oracle | verified | wip | demo |
| MODE-18 | Abort to the intro with a save offer | [MANUAL High Scores] [BYTES seg2:0x55c seg10:0x8568] [BYTES seg2:0x55c] | manual | verified | done | unknown |
| MODE-19 | Scoring: wave score, team and individual scores, essence captured | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 128] ids 2032–2039 [BYTES seg8:0x7be8] [BYTES seg13:0x1c32 seg13:0x1b4a] [ORACLE wave-0001] | oracle | verified | todo | unknown |
| MODE-20 | High-score ranking with game descriptions | [MANUAL High Scores] [BYTES ENG_LANG.DLL STRING 131] ids 2093–2095 [BYTES ENG_LANG.DLL STRING 132] ids 2096–2109 [BYTES seg6:0x6576] | manual | located | wip | unknown |
| MODE-21 | Demo death message with an order offer | [BYTES ENG_LANG.DLL STRING 146] id 2328 [BYTES ENG_LANG.DLL STRING 146] id 2329 [BYTES seg6:0x5dbd] [BYTES seg6:0x5e39 seg6:0x5e03] | code | understood | verified | demo |
| MODE-22 | Boss key (Alt+B): restores the window frame style, then minimizes the window | [BYTES ENG_LANG.DLL STRING 83] id 1312 [BYTES seg2:0x1486] [BYTES seg2:0xd85] | code | understood | todo | unknown |
| MODE-23 | Rating (not in the manual): raised when the player's ship is credited with kills and hits (P and W tables, ship kill_value; a kill's P term caps the rating at 500 000), by the race bonus and fixed awards; lowered by damage to the player's ship; halved (× 4/5 when DGROUP:0x95bc ≠ 0) when that ship is destroyed; 12 thresholds 26 000 … 700 000 give the rating level DGROUP:0x9334 that the wave generator reads | [BYTES seg8:0x7be8] [BYTES seg9:0x484c] [BYTES seg13:0x1c3a seg13:0x1b53 seg16:0xabc seg16:0xb19] | code | verified | done | unknown |
| MODE-24 | Kill points: when the player's ship is credited with destroying an object, the score rises by the object's pool entry of the DGROUP:0xb0e table (pools 0–13: 1000, 600, 1200, 900, 200, 0, 1000, 0, 3400, 500, 500, 0, 0, 5000; 0 for pools 14–20) | [BYTES seg8:0x7c3b] [BYTES seg8:0x7be8] | code | understood | verified | unknown |
| MODE-25 | .ded (DEAD) and .don (DONE!) files are written only with a score of at least 1000; the .don save at seg16:0x7235 follows a 50 000-point award | [BYTES seg6:0x887a] [BYTES seg16:0x7228] [BYTES seg6:0x5dbd] [BYTES seg6:0x8871 seg6:0x8880] [BYTES seg6:0x5e39] | code | verified | wip | unknown |
| MODE-26 | Save-name clash: a .ded/.don name whose existing file belongs to another game (header game id) becomes its first 5 characters plus a counter 1, 2, … until free | [BYTES seg6:0x8776] [BYTES seg6:0x8776 seg6:0x8a06 seg6:0x8a21] | code | verified | done | unknown |
| MODE-27 | Icon capture award: the player's capture adds (4 + defenders taken over) × 1000 to the score and the rating; a teammate's capture adds 1000 to each | [BYTES seg13:0x1c2a seg13:0x1c32 seg13:0x1c3a seg13:0x1b4a seg13:0x1b53] [ORACLE wave-0001] | oracle | verified | done | unknown |
| MODE-28 | Game play time: the frame counter DGROUP:0x5a8 (36 per second) is saved in the header and shown as minutes and seconds in Restore Game; whether a new game resets it [OPEN] | [BYTES seg6:0x8fac seg6:0x9754 seg7:0x819 seg7:0xb2d seg16:0x1f0c] [ORACLE core-0003] | oracle | located | done | unknown |

## SYS: Install, calibration, protection and help

| ID | Feature | Evidence | Spec | RE | Port | Edition |
|---|---|---|---|---|---|---|
| SYS-01 | Installer: components Inner Space, Ship Factory, Sound Effects, Voice Effects, Music Soundtrack, Screen Savers; directory; disk space | [MANUAL Installing] [BYTES INSTALL.EXE DIALOG 300] [BYTES INSTALL.EXE DIALOG 300] [BYTES INSTALL.EXE seg2:0x73c] | manual | verified | done | unknown |
| SYS-02 | Installer: personalise name and organisation | [BYTES INSTALL.EXE DIALOG 135] [ORACLE install-0001] [BYTES INSTALL.EXE DIALOG 135] [BYTES INSTALL.EXE seg2:0x2942] [ORACLE m2-accept-0001] | oracle | verified | done | unknown |
| SYS-03 | Installer: initial difficulty and speed (Slow 20, Normal 36, Fast 54, Red Hot! 72 frames/s) | [BYTES INSTALL.EXE DIALOG 1922] [ORACLE install-0001] [BYTES INSTALL.EXE DIALOG 1922] [BYTES INSTALL.EXE seg2:0x34a6] [ORACLE m2-accept-0001] | oracle | verified | verified | unknown |
| SYS-04 | Installer: full screen or resizable window | [BYTES INSTALL.EXE DIALOG 1774] [ORACLE install-0001] [BYTES INSTALL.EXE DIALOG 1774] [BYTES INSTALL.EXE seg2:0x33fa] [ORACLE m2-accept-0001] | oracle | verified | verified | unknown |
| SYS-05 | DeInstall and ReInstall | [MANUAL Installing] [BYTES INSTALL.EXE DIALOG 175] | manual | none | todo | unknown |
| SYS-06 | Master-disk copy protection: install from the master, one computer, one backup | [MANUAL Installing] | manual | none | todo | unknown |
| SYS-07 | INSTALL RELEASE: Security # and Release Code reset the master disk | [BYTES INSTALL.EXE DIALOG 891] | strings | none | todo | unknown |
| SYS-08 | Add-on installer (THEWORKS SETUP.EXE): upgrades keep registration | [BYTES theworks/SETUP.EXE DIALOG 300] | strings | none | todo | unknown |
| SYS-09 | Empty [Inner Space] `Path`: message, then INSPACE.INI regenerated | [ORACLE smoke-0001] [BYTES seg6:0x6d8] [BYTES seg6:0x1323] | oracle | understood | done | demo |
| SYS-10 | Calibrate measured at launch and stored | [MANUAL Optimizing for Your Computer] [ORACLE newgame-0001] [BYTES seg15:0x5f68] | oracle | understood | done | demo |
| SYS-11 | Install-time speed test picks the detail level | [MANUAL Detail Settings] [ORACLE install-0001] [BYTES INSTALL.EXE seg2:0x2b53] | oracle | verified | done | unknown |
| SYS-12 | Registration: the installer's personalization step (Name, Organization) registers the copy; ISPACE.DLL rewrites INSPACE.EXE #5500 110 and #5000 143 and writes SYSTEM.INI vidsp and 32BitSP and WIN.INI PDev; the title then reads Plus Edition with "Reg User" and no trial line | [MANUAL Ordering Instructions] [BYTES ENG_LANG.DLL DIALOG 693] [BYTES ENG_LANG.DLL STRING 142] id 2270 [BYTES ENG_LANG.DLL STRING 142] id 2271 [BYTES seg6:0x13e6] [ORACLE install-0001] [BYTES ISPACE.DLL seg10:0x4c68] [ORACLE start-0001] [BYTES INSTALL.EXE seg2:0x43da] [ORACLE m2-accept-0001] | oracle | verified | done | registered |
| SYS-13 | Demo trial-day counter on the title screen | [ORACLE smoke-0001] [BYTES ENG_LANG.DLL STRING 147] id 2341 [BYTES ENG_LANG.DLL STRING 147] id 2342 [BYTES seg15:0x6f9d] [ORACLE m2-accept-0001] | oracle | verified | done | demo |
| SYS-14 | Hard-drive validity check ("The game isn't valid on this hard drive.") | [BYTES ENG_LANG.DLL STRING 147] id 2343 [BYTES ENG_LANG.DLL STRING 147] id 2344 [BYTES seg10:0x885e] | strings | understood | done | unknown |
| SYS-15 | CD checks ("Drive %s is not a CD drive", "The CD in drive %s is not Inner Space") | [BYTES ENG_LANG.DLL STRING 159] id 2543 [BYTES ENG_LANG.DLL STRING 160] id 2544 | strings | none | todo | unknown |
| SYS-16 | Registered/Unregistered copy marks; INSPACE.EXE #5000 143 "Unregistered Copy ILLEGAL" | [BYTES ENG_LANG.DLL STRING 133] ids 2122–2124 [BYTES INSPACE.EXE 5000 143] [BYTES ISPACE.DLL seg10:0x4c68] [BYTES seg6:0x13e6] [ORACLE install-0001] [ORACLE start-0001] | oracle | understood | done | unknown |
| SYS-17 | Single instance ("Another version of Inner Space is already running!") | [BYTES DGROUP:0x4a0] [BYTES seg6:0x12c4] | code | understood | done | unknown |
| SYS-18 | Startup failures: insufficient memory, no free timer | [BYTES ENG_LANG.DLL STRING 133] id 2115 [BYTES ENG_LANG.DLL STRING 133] id 2116 [BYTES seg6:0x9f8] [BYTES DGROUP:0x4a0] | code | understood | todo | unknown |
| SYS-19 | Language DLL, voice DLL and help file chosen by Language; missing-file errors | [ORACLE newgame-0001] [BYTES DGROUP:0x779] [BYTES DGROUP:0x783] [BYTES seg10:0x6656] [BYTES seg6:0x13d0] | oracle | understood | todo | demo |
| SYS-20 | Static help: WinHelp file named from Language plus `_HELP.HLP`, with a context map | [MANUAL Contents] [BYTES DGROUP:0x113] [BYTES seg2:0x156b] | manual | understood | done | unknown |
| SYS-21 | Help menu: About Inner Space, User Manual, Playing Inner Space, General, Scores, This Game, Target, Weapons | [BYTES ENG_LANG.DLL MENU 101] [BYTES seg2:0x1559] [BYTES seg6:0x17f5] | code | understood | wip | unknown |
| SYS-22 | ORDER.TXT and README.TXT opened in Notepad | [BYTES ISPACE.DLL DGROUP:0x1d4] [BYTES ISPACE.DLL DGROUP:0x1dd] [BYTES ISPACE.DLL DGROUP:0x1f0] [BYTES INSTALL.EXE seg2:0x1346] | strings | verified | done | unknown |
| SYS-23 | CTL3D 3D dialogs | [BYTES DGROUP:0x26] [BYTES seg2:0x83] | code | understood | todo | unknown |
| SYS-24 | 8-bit palette: system colours read, entries 10–245 animated | [ORACLE depth8-0001] [BYTES ISPACE.DLL seg5:0x3596] [BYTES ISPACE.DLL seg5:0x34eb] | oracle | understood | todo | demo |
| SYS-25 | Display depth: 256 colours recommended; ships dithered at 16 colours | [MANUAL Ship Factory] [ORACLE depth8-0001] [BYTES seg6:0x1716] | oracle | understood | todo | demo |
| SYS-26 | Timers: one 1000 ms window timer; idle-loop frame pacing with timeGetTime and GetCurrentTime | [ORACLE newgame-0001] [BYTES seg7:0x0] [BYTES seg2:0x390] | oracle | understood | todo | demo |
| SYS-27 | Yields to background tasks | [MANUAL Troubleshooting] [MANUAL Optimizing for Your Computer] | manual | none | todo | unknown |
| SYS-28 | "Setup/Options Dialog is already in use by another app." | [BYTES ENG_LANG.DLL STRING 139] id 2220 [BYTES ISPACE.DLL seg9:0x1546] | strings | verified | done | unknown |
| SYS-29 | Random numbers: INSPACE's one Microsoft C rand() (state × 214013 + 2531011, bits 16–30), seeded from the low word of GetCurrentTime on each screen-state change, when the wave HUD is built and in seg11:0xa4a6 | [BYTES seg5:0xdc] [BYTES seg2:0x1b6b] [ORACLE probe-0001] | oracle | understood | todo | demo |
| SYS-30 | Adaptive frame threshold: every 250 ms (frames off target by more than 1) and every 1000 ms (frames strictly within 9 of target) the pass threshold is multiplied by frames/target, toward FrameRateSet in the wave and toward fixed targets in states 0, 2, 3, 6, 8, 9 and the help-window pass (72 frames/s; 32, or a record field, in parts of state 6); state 5 never adapts; 16-bit products wrap | [BYTES seg7:0x9ed] [BYTES seg7:0x2206] | code | understood | todo | unknown |
| SYS-31 | Cursor nudge: while DGROUP:0x95bc is clear, from 10 s after start and at most every 20 s, the timer handler sets the cursor to x−1, x, x+1 of the position saved at start-up, in a 3-step cycle; purpose [OPEN] | [BYTES seg2:0x1244] | code | understood | todo | unknown |
| SYS-32 | Debug traces (GMAIN, WndProc, GameFrame 1/2/3 and Frame, each with iMainSmart) reach OutputDebugString only while INI Aux is set; the seg2 traces print only in game state 1 | [BYTES seg13:0x4eca] | code | understood | todo | unknown |
| SYS-33 | When <Windows directory>\INSPACE.INI is missing and GRMSETUP.EXE is in the program directory, seg6:0x6d8 runs it with WinExec and returns 0 | [BYTES seg6:0x791] | code | understood | todo | unknown |
| SYS-34 | Saved games and MASTER.BOD/MASTER.SHP are written as GlobalSize-rounded blocks (32 bytes under Wine), and the save reader fails without the padding | [BYTES seg6:0x8aec] [BYTES FACTORY.EXE seg4:0x26d4] [ORACLE core-0003] | oracle | understood | wip | unknown |
| SYS-35 | Message formatter directive R picks one of n consecutive strings with rand() % n + base | [BYTES seg10:0xa332] | code | understood | todo | unknown |
