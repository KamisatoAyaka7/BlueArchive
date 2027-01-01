# BlueArchive
StudentExamManagementSystem

A Qt 6 Widgets desktop application for maintaining a class's exam results and
exploring how each student is progressing. The interface keeps the original
BlueArchive theme: the background illustration, translucent main window, bold
monospace typography, pastel SSR / SR / R cell highlights and the classic
toolbar-menu + tabs layout. The refactor adds a consistent icon set and a trend
page for scores and ranks.

## Screenshots

Screenshots use the bundled `SHOWCASE` class. The main views keep the original
BlueArchive backdrop, translucent window, typography and pastel cell marks.

| Overview | Score trend |
| --- | --- |
| ![Student overview](docs/screenshots/overview.png) | ![Score trend](docs/screenshots/trend-score.png) |

| Rank trend | Total rank and missing data |
| --- | --- |
| ![Rank trend](docs/screenshots/trend-rank.png) | ![Total rank](docs/screenshots/trend-total-rank.png) |

Missing subjects do not silently become zeros; an incomplete total is left as a
gap instead:

![Missing total data](docs/screenshots/trend-missing-data.png)

## Features

- **Three editable perspectives** - view and edit the same data by student, by
  exam or by subject. Every cell maps to one `(student, exam, subject)` entry.
- **Trend charts** - open `View -> ViewTrends` or the `Trends` toolbar button.
  Pick a student, a subject or `Total`, and `Score` or `Rank`:
  - actual results are drawn as a solid blue line, targets as a dashed amber
    line;
  - rank charts put rank 1 at the top, and "Up" always means an improvement;
  - hovering a point shows exact actual/target values and the change;
  - the table under the chart lists every exam and the change from the previous
    recorded result.
  - From a data view, the `Trend` button opens the chart for the current student
    and the selected subject cell.
- **Icons** - menu actions, toolbar buttons, dialog buttons and chart controls
  use a matching SVG icon family (`icons/`, compiled through `logo.qrc`).
- **Safe adding and editing** - add forms validate the whole grid before
  touching the data, duplicate students / exams / subjects are rejected, empty
  cells mean "no data", and an invalid cell edit is reverted instead of being
  silently left on screen.
- **Robust persistence** - data is stored in the original JSON layout.
  `Save` / `Ctrl+S` replaces each file atomically, stale student files are
  removed so a deleted student cannot reappear after reloading, and closing the
  window saves automatically. Deleting a missing student / exam / subject is
  reported instead of corrupting the vectors. Reloading with unsaved edits asks
  for confirmation, and JSON files that are not part of the loaded class (for
  example a backup copied into `students_data` while the app is running) are
  never deleted. Every `*.json` present when a class is loaded is treated as a
  student record. Legacy quirks the old app allowed (blank/duplicate names,
  negative or out-of-range numbers, student grids larger than `basic.json`) are
  repaired on load and reported; recorded rows and columns are never silently
  truncated.

## Build

Requirements: Qt 6 with the Widgets and SVG modules, a C++17 compiler and
qmake. Tested with Qt 6.11.1 and MinGW 13.1 on Windows.

```sh
mkdir build && cd build
qmake ../Archive.pro
make -j4            # mingw32-make -j4 on Windows
```

The executable expects its `data/` folder next to it:

```sh
cp -r ../data .
./BlondeArchive     # release/BlondeArchive.exe on Windows
```

On Windows, `windeployqt --release release\BlondeArchive.exe` copies the Qt
runtime and SVG icon plugins, and `data/` should be copied to `release\data`.

### Tests

The core tests (model, database, trend calculations) live in `tests/`.
See [tests/README.md](tests/README.md) for the build and run commands.

## Data layout

```
data/
  bg.png, about.txt, help.txt
  <CLASS>/
    basic.json                  {"subjects": [...], "exams": [...]}
    students_data/<id>.json     {"name": "...", "data": [...]}
```

Two classes are bundled: the original `DEMONSTRATION` (unchanged) and
`SHOWCASE`, a denser five-student / five-exam / five-subject class with rising
and falling results, targets, and a few deliberately missing values so the
trend page can be explored immediately.

Each subject cell in `data` is `[goalRank, realRank, goalScore, realScore]`.
In the UI a cell reads `actualScore,actualRank` or
`actualScore/targetScore,actualRank/targetRank`. `0,0` means the value was not
recorded. A target needs both its score and rank; a half-specified target is
rejected as invalid input. Scores are kept to three decimals, matching what
the tables show; a recorded rank with score 0 counts as a recorded zero score.
Existing data files remain compatible: loading only pads or extends the
configured lists and repairs legacy outliers, it never truncates recorded
student rows or columns. Any repairs are reported in a notice after loading.

Total-score and total-rank trends are derived at view time:

- **Total score** sums every subject score for the selected student in each
  exam; **target total** sums every target score. A total is only shown when
  every subject has a recorded actual score (or every subject has a target):
  a missing subject is not silently treated as zero.
- **Total rank** is not stored in the data files. It ranks the complete total
  scores of every student for that exam; tied totals share the same rank, and
  students missing a subject are not ranked for that exam. **Target total
  rank** ranks complete target totals the same way.

Rank and target details for a single subject come straight from its stored
values.

## Project layout

| File | Responsibility |
| --- | --- |
| `student.h/.cpp` | `Subject`, `Exam`, `Student` value types; text parsing/formatting |
| `database.h/.cpp` | JSON loading/saving, validation, atomic add/delete/cell updates |
| `scoretable.h/.cpp` | shared perspective-aware `ScoreTable` and tabbed `ScoreViewer` |
| `editorpage.h/.cpp` | shared add form for students, exams and subjects |
| `trenddata.h/.cpp` | trend series and change calculations (no widgets) |
| `trendchart.h/.cpp` | dependency-free `QPainter` line chart with hover details |
| `trendviewer.h/.cpp` | student / subject / metric controls, chart and history table |
| `mainwindow.h/.cpp` | toolbar menus, shortcuts, page switching, saving, background |
| `accessdialog.h/.cpp`, `confirmbox.h/.cpp` | class chooser and delete prompt |
| `utils.h/.cpp` | icons, original cell colour rules, file helpers |
| `icons/` | SVG icon family (Blue Archive pastel palette) |
| `tests/` | Qt Test suite for the non-UI core |

The old per-entity `*viewer.*` and `*editor.*` classes were removed; their
duplicated table code now lives in `ScoreTable` / `ScoreViewer` and
`EditorPage`.

## Shortcuts

| Key | Action |
| --- | --- |
| `Ctrl+S` | Save |
| `Ctrl+R` | Reload from disk (asks before discarding unsaved edits) |
| `F1` | Help |
