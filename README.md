# SlaysGen — 2K26 MIDI Generator для FL Studio

VST3-плагин, который генерирует MIDI-паттерны в трендовых стилях 2026 года
(с особым упором на **DARIACORE**) и умеет сохранять их в `.mid` файлы.
Меню тональности: тон (тоника) + гамма.

## Стили

| id | Стиль | BPM по умолчанию |
|----|-------|------------------|
| `trendy2k26` | **2K26 TRENDY** | 140 |
| `dariacore` | **DARIACORE** | 175 |
| `driftphonk` | DRIFT PHONK | 132 |
| `brazilphonk` | BRAZILIAN PHONK | 140 |
| `jersey` | JERSEY CLUB | 142 |
| `hyperpop` | HYPERPOP | 168 |
| `nightcore` | NIGHTCORE | 172 |
| `sigilkore` | SIGILKORE | 155 |
| `breakcore` | BREAKCORE | 190 |
| `liquiddnb` | LIQUID DNB | 174 |
| `wave` | WAVE | 145 |
| `rage` | RAGE / PLUGG | 140 |
| `ukg` | UK GARAGE | 132 |

Каждый стиль — это свой набор: барабанные сеты (включая triplet-кики Jersey
и 32nd-брейкбиты Dariacore), бас-паттерны (808, offbeat-pump, rolling),
аккордовые партии и мелодические генераторы (stutter-арпы, cowbell-риффи,
vocal-chop мотивы и т.д.).

## Гаммы (меню тона)

Минор · Мажор · Гармонический минор · Мелодический минор · Дорийский ·
Фригийский · Миксолидийский · Лидийский · Фригийский доминантный ·
Украинский дорийский

Тон (тоника): C … B (включая♯/♭).

## Установка (FL Studio, Windows)

1. Скачай артефакт `SlaysGen-Windows-VST3` из GitHub Actions
   (Actions → последний успешный run → Artifacts).
2. Распакуй — внутри папка `SlaysGen.vst3`.
3. Скопируй её в `C:\Program Files\Common Files\VST3`
   (или в любую папку, которая добавлена в поиск плагинов FL).
4. FL Studio → Options → File Settings → «Manage plugins» / Plugin manager →
   «Refresh plugin list (fast scan)».
5. Найди **SlaysGen** (VST3, Instrument) и добавь на канал.

Есть также `SlaysGen-Standalone.exe` — можно запустить отдельно, без FL,
просто чтобы послушать генератор.

### macOS

Артефакт `SlaysGen-macOS-VST3`. Положи в `~/Library/Audio/Plug-Ins/VST3/`.
Если macOS ругается на подпись:
`xattr -cr "/path/to/SlaysGen.vst3"`.

## Использование в FL

1. Поставь SlaysGen на канал-генератор (как инструмент).
2. Выбери **СТИЛЬ** → **ТОН** → **ГАММУ** → **БАРЫ** → **BPM**.
   Паттерн перегенерируется сразу при любом изменении.
3. Жми Play в FL — паттерн игрет в такт транспорту (синхрон по PPQ хоста).
   Пока транспорт стоит — крутится внутренние часы на BPM паттерна.
4. Кнопка **СГЕНЕРИРОВАТЬ** — новый рандомный seed (другой мотив).
5. Кнопка **ЭКСПОРТ .MID** — сохрани файл:
   - 4 трека: drums (канал 10), bass, chords, lead;
   - формат 1, 480 PPQ, темп и таймсигнатура прописаны.
6. Перетащи `.mid` в плейлист/piano roll FL — и дальше работай с ним как
   с обычным MIDI (можно раскидать по своим плагинам).

Внизу окна — статус: стиль, тональность, длина, BPM, количество нот, seed.
Piano-roll превью показывает все 4 партии цветами:

- 🔴 drums · 🟢 bass · 🔵 chords · 🟡 lead

## CLI (без плагина)

```bash
slays-cli --style dariacore --root F --scale phrygian --bars 8 --seed 42 --out dariacore.mid
slays-cli --list-styles
slays-cli --list-scales
```

## Сборка исходников

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DSLAYSGEN_BUILD_PLUGIN=ON
cmake --build build --parallel
./build/slays-tests        # тесты движка
./build/slays-cli --list-styles
```

- `SLAYSGEN_BUILD_PLUGIN=OFF` — соберёт только движок + CLI (без JUCE, без X11).
- Для плагина нужен интернет (CMake качает JUCE 8.0.15 с GitHub).
- CI (GitHub Actions) собирает: Linux (проверка + тесты + превью .mid),
  Windows VST3, macOS VST3.

## Структура

```
engine/   — движок: стили, гаммы, генераторы, writer MIDI (чистый C++17)
cli/      — slays-cli
tests/    — slays-tests (150k+ проверок)
plugin/   — JUCE VST3: процессор, редактор, preview-синт
```

## Лицензия

MIT (самодостаточный код). JUCE распространяется под GPLv3/LGPLv3 —
собранный плагин распространяется на условиях GPL.
