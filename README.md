# LAND — MS-DOS / CGA 640x200 Port of PDP-11 `LAND.SAV`

A port of the PDP-11 / UKNC-era game **LAND** (`LAND.SAV`) to MS-DOS in C89 targeting **CGA 640x200** mode, complete with reverse-engineering tools, asset extractors, and differential test verification against the original binary.

---

## Table of Contents

* [English](#english)
  * [About the Original Binary](#about-the-original-binary)
  * [Binary Layout](#binary-layout)
  * [Gameplay Mechanics](#gameplay-mechanics)
  * [MS-DOS / CGA Port](#ms-dos--cga-port)
  * [Extra Levels](#extra-levels)
  * [Tools & Verification](#tools--verification)
  * [Milestones](#milestones)
* [Русский](#русский)
  * [О оригинальном бинарнике](#о-оригинальном-бинарнике)
  * [Структура бинарника](#структура-бинарника)
  * [Игровые механики](#игровые-механики)
  * [Порт под MS-DOS / CGA](#порт-под-ms-dos--cga)
  * [Дополнительные уровни](#дополнительные-уровни)
  * [Инструменты и верификация](#инструменты-и-верификация)
  * [Этапы разработки](#этапы-разработки)

---

## English

### About the Original Binary

* **Format & Target:** RT-11 `.SAV` image (25,088 bytes, entry `0o512`, `SP` `0o1000`), written for an Electronika-class PDP-11 clone with a **640x288, 1 bpp memory-mapped display**: address register `176640`, data register `176642` (byte writes), 80 bytes per scanline, `bit 0` = leftmost pixel, lit pixel = `0` in video RAM (sprite bytes are stored complemented). Keyboard registers: `177560/62`.
* **Core Game:** 11 original levels of `50x16` tiles (each tile `8x16` px). Collect all gold (`H`), reach the top/door row, and avoid two chasing enemies and lava.
* **HUD & Speed:** Status line shows *Score / Range / Attempts* (starting lives = `20`). *Range* (`0`–`7`, selected on the title screen) controls game speed via busy-wait length.
* **Extra Content:** Includes tooling to import additional levels found in other game variants.

### Binary Layout

| File Offset | Content |
|---|---|
| `0x0200-0x14FF` | Game code (starts at `0o1000`) |
| `0x15C8-0x3827` | 11 levels, 800 bytes each, ASCII, stored **in reverse play order** (play starts at the last one) |
| `0x3828-0x3B47` | Working copy of the current level (also saved in the image) |
| `0x3B48-0x4600` | Sprites (1-wide tiles: 16 B; 2-wide actors: 32 B; fonts), logo glyphs at `0x3EF1` |
| `0x5000-0x6000` | RT-11 Pascal-style runtime / I/O start-up |

**Tile legend:**

* `#` — solid wall
* `-` — diggable dirt
* `M` — thin platform (can stand on it, fall through it, or climb through it)
* `[` `]` — two-cell ladder (always a pair)
* `H` — gold
* `{` `|` `}` `~` — 4-phase animated lava (flows down, otherwise left)
* `(` `)` — exit door
* `1`–`4` — dug hole regrowing timer (invisible in level files)

### Gameplay Mechanics

* **Movement & Controls:** Actors are 2 tiles wide. Keys `8` / `5` / `4` / `6` (plus cursor codes) move; `7` digs left, and *any other key* digs right (e.g., `9`, `X`). `;` skips the level, `ESC` stands still, `Q` returns to title, and `Ctrl-L` speeds up.
* **Walking & Ladders:** Walking continues automatically (repeating the last directional key). Ladders must be entered from the `[` half.
* **Digging:** A digging "beam" advances 1 cell per frame and turns the first `-` it hits into a hole that regrows in ~200 frames.
* **Scoring, Goals & Enemies:** Collecting all gold and reaching the top row awards `+100` pts and `+1` attempt. Each enemy `i` moves every 2nd frame, chases horizontally, climbs ladders toward the player, falls, and dies in lava (respawning at the top). Touching an enemy costs 1 life and reloads the level (restoring gold while keeping score).

### MS-DOS / CGA Port

* `src/land.c` — Game logic translated function by function from the disassembly (with original octal addresses in comments).
* `src/gfx_cga.c` — CGA mode 6 (`0xB800`, interleaved scanlines) renderer and keyboard input.
* `src/gfx_host.c` — Headless test backend.
* `src/assets.[ch]` — Generated assets: 11 levels in play order, sprites (MSB-left, lit = `1`), and logo glyphs.
* **Scaling (`288 -> 200`):** Tiles become `8x12` (rows OR-merged, 4 of 16 pairs), giving a `400x192` playfield with the HUD placed in the remaining 240 px on the right. Sprites are scaled at startup by `scl()` (adjust `TH` for other heights).
* **Build:** `BUILD.BAT` targets **Turbo C 3.0** (small memory model). Because Turbo C is not available in this environment, the code is written to pass `gcc -std=c89 -pedantic` and isolates `dos.h` / `conio.h` calls inside `src/gfx_cga.c`.

### Extra Levels

`tools/extract_levels_extra.py ORIG VARIANT_DIR .` extracts **31 extra levels** not present in the original `LAND.SAV` (from `LAND1` / `LAND2` / `LAND4` / `LANDR` / 15,360-byte `LAND.SAV` variants):

* Writes `assets/levels_extra/*.txt` and `assets/levels_extra/INDEX.txt`.
* Writes `src/levels_extra.inc` in the same format as `level_data` in `src/assets.c`.
* **To enable:** Paste the `.inc` blocks into `level_data[][]` after the final original level and set `NUM_LEVELS` to `42` in `src/assets.h`. Verified on the host build across all 42 levels; the data segment stays around ~50 KB, fitting within Turbo C's small model.

### Tools & Verification

* `tools/dis11.py` — PDP-11 disassembler.
* `tools/extract.py LAND.SAV outdir` — Extracts levels as text, sprite PNGs and sprite sheet, intro images (exact `640x288` and CGA `640x200`), and generates `src/assets.[ch]`.
* `tools/extract_levels_extra.py` — Extracts extra levels from variant builds into `assets/levels_extra/` and `src/levels_extra.inc`.
* `tools/emu11.py` — Lightweight PDP-11 emulator.
* `test/emu_trace.py` — Runs the original binary with a scripted key input sequence.
* `test/host_main.c` — Runs the C port with the same scripted input sequence.
* `test/difftest.sh` — Compares per-frame state between the original binary and the port (player and enemy positions, score, lives, gold, key state, and a checksum of the full map including lava and regrow timers). Random test scripts covering digging, deaths, and gold pickup achieved bit-identical state comparisons.

### Milestones

1. Reverse engineering + extraction ✔
2. Renderer / levels / title ✔
3. Player, digging, gravity ✔
4. Enemies, lava, death, level flow ✔
5. Differential verification ✔ *(open: real-hardware timing tuning in `tick()`)*

---

## Русский

### О оригинальном бинарнике

* **Формат и платформа:** образ RT-11 `.SAV` (25 088 байт, точка входа `0o512`, `SP` `0o1000`), написанный для клона PDP-11 класса «Электроника» с **дисплеем 640x288 (1 bpp) с отображением в память**: регистр адреса `176640`, регистр данных `176642` (запись по байтам), 80 байт на строку развёртки, `bit 0` — самый левый пиксель, светящийся пиксель = `0` в видеопамяти (байты спрайтов хранятся в инвертированном виде). Клавиатура: `177560/62`.
* **Основа игры:** 11 оригинальных уровней размером `50x16` тайлов (размер тайла `8x16` px). Нужно собрать всё золото (`H`), добраться до верхнего ряда / двери и избегать двух преследующих врагов и лавы.
* **Статусная строка и скорость:** отображает *Score / Range / Attempts* (начальные жизни = `20`). *Range* (`0`–`7`, выбирается на титульном экране) задаёт скорость игры через длину цикла ожидания.
* **Дополнительные уровни:** поддержано извлечение уровней из других найденных вариантов игры.

### Структура бинарника

| Смещение в файле | Содержимое |
|---|---|
| `0x0200-0x14FF` | Код игры (начинается с `0o1000`) |
| `0x15C8-0x3827` | 11 уровней по 800 байт в ASCII, хранятся **в обратном порядке прохождения** (игра начинается с последнего) |
| `0x3828-0x3B47` | Рабочая копия текущего уровня (также сохранена в образе) |
| `0x3B48-0x4600` | Спрайты (тайлы шириной 1: 16 Б; персонажи шириной 2: 32 Б; шрифты), символы логотипа с `0x3EF1` |
| `0x5000-0x6000` | Рантайм в стиле Pascal / инициализация ввода-вывода RT-11 |

**Обозначения тайлов:**

* `#` — твёрдая стена
* `-` — копаемая земля
* `M` — тонкая платформа (можно стоять на ней, падать сквозь неё или спускаться/подниматься по ней)
* `[` `]` — лестница шириной в две клетки (всегда парой)
* `H` — золото
* `{` `|` `}` `~` — анимированная лава в 4 фазах (течёт вниз, иначе влево)
* `(` `)` — выходная дверь
* `1`–`4` — таймер зарастания выкопанной ямы (невидим в файлах уровней)

### Игровые механики

* **Управление:** персонажи имеют ширину 2 тайла. Клавиши `8` / `5` / `4` / `6` (а также коды курсора) задают движение; `7` копает влево, *любая другая клавиша* копает вправо (например, `9`, `X`). `;` пропускает уровень, `ESC` останавливает, `Q` возвращает на титульный экран, `Ctrl-L` ускоряет работу.
* **Ходьба и лестницы:** ходьба продолжается автоматически (повторяется последнее направление). Заходить на лестницу нужно со стороны половины `[`.
* **Копание:** «луч» копания проходит по 1 клетке за кадр и превращает первый встреченный `-` в яму, которая зарастает примерно за 200 кадров.
* **Очки, прохождение и враги:** при сборе всего золота и выходе на верхний ряд начисляется `+100` очков и `+1` попытка. Каждый враг `i` ходит каждый 2-й кадр, преследует по горизонтали, поднимается по лестницам к игроку, падает и погибает в лаве (возрождаясь сверху). Столкновение с врагом стоит жизни и перезапускает уровень (золото восстанавливается, очки сохраняются).

### Порт под MS-DOS / CGA

* `src/land.c` — игровая логика, перенесённая функция за функцией из дизассемблера (исходные восьмеричные адреса указаны в комментариях).
* `src/gfx_cga.c` — вывод в CGA mode 6 (`0xB800`, чередующиеся строки) и обработка клавиатуры.
* `src/gfx_host.c` — тестовый бэкенд без графики (headless).
* `src/assets.[ch]` — сгенерированные данные: 11 уровней в порядке прохождения, спрайты (старший бит слева, светящийся пиксель = `1`), символы логотипа.
* **Масштабирование `288 -> 200`:** тайлы приводятся к размеру `8x12` (строки объединяются по `OR`, 4 пары из 16), игровое поле `400x192`, HUD размещается в свободных 240 px справа. Спрайты масштабируются при старте функцией `scl()` (для другой высоты можно изменить `TH`).
* **Сборка:** `BUILD.BAT` рассчитан на **Turbo C 3.0** (модель памяти `small`). Поскольку в данном окружении Turbo C недоступен, исходники проходят `gcc -std=c89 -pedantic`, а вызовы `dos.h` / `conio.h` изолированы в `src/gfx_cga.c`.

### Дополнительные уровни

Скрипт `tools/extract_levels_extra.py ORIG VARIANT_DIR .` извлекает **31 дополнительный уровень**, отсутствующий в оригинальном `LAND.SAV` (из вариантов `LAND1` / `LAND2` / `LAND4` / `LANDR` / `LAND.SAV` размером 15 360 байт):

* Создаёт `assets/levels_extra/*.txt` и `assets/levels_extra/INDEX.txt`.
* Создаёт `src/levels_extra.inc` в том же формате, что и `level_data` в `src/assets.c`.
* **Подключение:** вставьте блоки из `.inc` в `level_data[][]` после последнего оригинального уровня и задайте `NUM_LEVELS` равным `42` в `src/assets.h`. Проверено на host-сборке для всех 42 уровней; сегмент данных составляет около 50 КБ и укладывается в `small`-модель Turbo C.

### Инструменты и верификация

* `tools/dis11.py` — дизассемблер PDP-11.
* `tools/extract.py LAND.SAV outdir` — выгружает уровни в текст, PNG-спрайты и спрайт-лист, заставку (в точном разрешении `640x288` и в CGA `640x200`), а также генерирует `src/assets.[ch]`.
* `tools/extract_levels_extra.py` — извлекает дополнительные уровни из других сборок в `assets/levels_extra/` и `src/levels_extra.inc`.
* `tools/emu11.py` — небольшой эмулятор PDP-11.
* `test/emu_trace.py` — запускает *оригинальный* бинарник по сценарию нажатий клавиш.
* `test/host_main.c` — запускает порт с тем же сценарием ввода.
* `test/difftest.sh` — пошагово сравнивает состояние игры по кадрам (координаты игрока и врагов, очки, жизни, золото, состояние клавиш и контрольную сумму всей карты включая лаву и таймеры зарастания). На случайных сценариях с копанием, гибелями и сбором золота получено побитовое совпадение состояний.

### Этапы разработки

1. Реверс-инжиниринг и извлечение данных ✔
2. Рендерер / уровни / титульный экран ✔
3. Игрок, копание, гравитация ✔
4. Враги, лава, гибель, смена уровней ✔
5. Дифференциальная верификация ✔ *(в планах: подстройка таймингов на реальном железе в `tick()`)*
```[cite: 1]

---

