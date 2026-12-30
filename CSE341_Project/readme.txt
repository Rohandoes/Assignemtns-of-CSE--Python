==============================================================================
  __  __ _____ __  __  ___  ______   __
 |  \/  | ____|  \/  |/ _ \|  _ \ \ / /
 | |\/| |  _| | |\/| | | | | |_) \ V /
 | |  | | |___| |  | | |_| |  _ < | |
 |_|  |_|_____|_|  |_|\___/|_| \_\|_|
     _    ____   ____ _   _ ___ _____ _____ ____ _____
    / \  |  _ \ / ___| | | |_ _|_   _| ____/ ___|_   _|
   / _ \ | |_) | |   | |_| || |  | | |  _|| |     | |
  / ___ \|  _ <| |___|  _  || |  | | | |__| |___  | |
 /_/   \_\_| \_\\____|_| |_|___| |_| |_____\____| |_|

                  --- THE CORRUPTED CORE ---
       Pure 8086 Assembly Memory-Strategy Game for EMU8086
==============================================================================

  Language  : 8086 Assembly (.MODEL SMALL, .STACK 100H)
  Assembler : EMU8086 (Zero external libraries, single .ASM file)
  Size      : 2,244 lines | 86.7 KB | 40 modular procedures
  Interface : 80x25 16-color DOS UI + INT 33h Mouse & INT 16h Keyboard

------------------------------------------------------------------------------
 01. ABOUT THE GAME
------------------------------------------------------------------------------

  A computer's central memory core has suffered severe corruption. As the
  Memory Architect, your mission is to memorize the memory map before it
  cloaks itself, safely allocate clean blocks, expose hidden corruption,
  defragment memory, quarantine bad sectors via recovery puzzles, and
  restore the core before System Integrity hits 0% or you run out of ops.

  CORE LOOP:
    [3s PREVIEW] --> [HIDE AS ?] --> [TAP/ALLOC] --> [SCAN O/!] --> [REPAIR]

    * Every match loads 1 of 8 layouts and injects 15%-35% random X blocks.
    * You get 3 seconds to memorize the 5x5 grid before tiles hide as '?'.
    * Tapping a corrupted block secretly disguises itself as Allocated ('A')
      until you run [3] SCAN!
    * Running [3] SCAN reveals safe ('O') vs bad ('!') taps, deducts -5%
      integrity per bad tap, and spreads corruption to a free block.
    * Winning [5] RECOV actively quarantines a corrupted block (X -> Q) and
      boosts System Integrity.
    * Complete all 4 objectives within 25 operations (MAX_OPS), then open
      [6] CORE and press [R] RESTORE for your final Rank (S / A / B / C).

------------------------------------------------------------------------------
 02. QUICK START (EMU8086)
------------------------------------------------------------------------------

  1. Open EMU8086.
  2. File -> Open -> select MEMARCH.ASM.
  3. Click "Emulate" (or "Compile" to build a standalone DOS .EXE).
  4. Click "Run" in the emulator window.

  TIP: For smooth real-time mouse clicking, use EMU8086's "external -> run"
       (or run the compiled .EXE in DOSBox / native DOS).

------------------------------------------------------------------------------
 03. CONTROLS (MOUSE + KEYBOARD)
------------------------------------------------------------------------------

  +-----------------------+------------------------------------------------+
  | INPUT                 | ACTION                                         |
  +-----------------------+------------------------------------------------+
  | Left-Click on Tile    | Select & allocate a block (1..25)              |
  | Left-Click on Button  | Trigger any bottom-bar or screen button        |
  | Arrow Keys + Enter    | Move grid cursor and allocate selected block   |
  | Keys 1 - 6            | Trigger Features 1 through 6 directly          |
  | Key H                 | Open Help screen                               |
  | Key X / Esc           | Exit / Cancel / Back                           |
  | Keys 1 - 4 / Click    | Enter sequence pads in [5] Recovery Challenge  |
  | Key R / Enter / Click | Final Core Restore inside [6] Core Dashboard   |
  +-----------------------+------------------------------------------------+

  MEMORY BLOCK LEGEND:
    .  Free         (Safe to allocate)
    A  Allocated    (Claimed clean memory)
    X  Corrupted    (Hidden threat - disguises as 'A' if tapped!)
    P  Protected    (Fixed OS anchor - cannot be altered or moved)
    Q  Quarantined  (Neutralized corruption via Recovery Challenge)
    ?  Hidden       (Unrevealed tile after the 3-second preview)

------------------------------------------------------------------------------
 04. THE SIX CORE FEATURES
------------------------------------------------------------------------------

  [1] INIT   - Memory Grid Initialization & 3-Second Preview
               Loads 1 of 8 preset 75-byte layouts (never repeating the last),
               injects 4-8 random corrupted blocks, calculates dynamic health,
               runs a 3-second BIOS-clock countdown (INT 1Ah), then hides '?'.

  [2] ALLOC  - Memory Allocation (Click, Arrows+Enter, or Typed 1..25)
               Validates free/protected/quarantined/allocated states; tapping
               a hidden X block sets TAP_NEW and fakes 'A' until Scan.

  [3] SCAN   - Corrupted Memory Detection & Contagion
               Audits tapf[0..24] for TAP_NEW hits on X blocks (-5% each +
               corrupt_free_block spread; hitting all remaining X = 0% loss),
               displays Scan View ('O' safe / '!' bad), then re-hides tiles.

  [4] DEFRAG - Two-Pointer In-Place Memory Defragmentation
               Uses forward REPNE SCASB (first Free) + backward STD/REPNE
               SCASB (last Allocated) to compact memory while preserving P, Q,
               and X blocks. Displays BEFORE vs AFTER 5x5 maps (costs 2 ops).

  [5] RECOV  - Memory Recovery Challenge (4 -> 5 -> 6 Digits)
               Displays a random sequence for 1.5s (INT 15h/86h), masks it as
               ??????, accepts 4 clickable pads or keys 1-4 (3 attempts), and
               validates in 1 instruction with REPE CMPSB. Win quarantines 1 X!

  [6] CORE   - System Integrity Dashboard & Final Core Restoration
               Renders 5 proportional bar charts (counts[0..4]), live telemetry
               (scans, defrags, recoveries, moved, ops left), and gates Final
               Restore with REPE SCASB across all 4 objective flags.

------------------------------------------------------------------------------
 05. TECHNICAL HIGHLIGHTS & COURSE REQUIREMENTS
------------------------------------------------------------------------------

  * ARRAYS (Mandatory Requirement #1):
      mem_grid[25B], grid_img[25W], mem_backup[25B], hid_img[25W],
      mrk_img[25W], tapf[25B], counts[5B], obj_flags[4B], seq_buf[6B],
      inp_buf[6B], tile_pos[25W], count_pos[5W].

  * PROCEDURES (Mandatory Requirement #2):
      40 focused PROC...ENDP subroutines covering all 6 features, rendering,
      input hit-testing, RNG, and state management.

  * EMU8086 SPEED ENGINEERING:
      - Pre-baked 80x25 screen buffers in .DATA (s_main sits at offset 0 so
        cell offsets address memory directly).
      - Single BIOS call per screen: INT 10h / AX=1302h with CX=1999 (avoids
        real-BIOS scroll on cell 2000).
      - Unrolled 5-tiles-per-row renderer (LODSW + 3x STOSW).
      - Hardware idioms: AAM (2-digit decimal without DIV), REP MOVSW,
        REPNE SCASB, REPE CMPSB, REPE SCASB, JCXZ.

  * BIOS & DOS INTERRUPTS USED (6 Total):
      INT 33h (9x)  Mouse detect, cursor, 3x-per-loop polling & release wait
      INT 10h (8x)  80x25 video mode, blink off, 1-call screen blit (1302h)
      INT 16h (6x)  Non-blocking keyboard poll, key reads, buffer draining
      INT 1Ah (5x)  18.2 Hz BIOS timer for 3s preview countdown & PRNG seed
      INT 15h (2x)  Microsecond waits (1.5s memorize / 0.6s wrong feedback)
      INT 21h (1x)  Clean DOS termination (AX=4C00h)

------------------------------------------------------------------------------
 06. REPOSITORY CONTENTS
------------------------------------------------------------------------------

  memory_architect/
   |-- MEMARCH.ASM                 Complete playable 8086 game (2,244 lines)
   |-- MEMORY_ARCHITECT_Pitch.pdf  14-slide faculty pitch presentation
   |-- MEMARCH_VIVA_STUDIO.html    Offline interactive viva & code explorer
   +-- README.txt                  This file

==============================================================================
  Built for Assembly Language & Microprocessor Systems | Pure 8086 / EMU8086
==============================================================================
