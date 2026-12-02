# UIKit: спецификация нового тулкита меню (q3_ui)

Статус: черновик, до реализации.
Область: новый модуль `code/be_ui/` внутри ui.qvm OSP2-BE. Старое меню `code/q3_ui/` сохраняется. HUD и cgame сюда не входят.

Принятые решения:

- Движок не меняется. Используются только стандартные трапы ui и расширения, которые мод уже проверяет через `trap_GetValue`.
- Старое меню остаётся целиком. Какое меню работает, решает cvar `be_newMenu` (0 — старое, 1 — новое) один раз при запуске UI. Смена требует `vid_restart`.
- Новое меню — отдельный модуль `code/be_ui/`. Изменения в `q3_ui` сведены к нескольким точкам (раздел 3.2).
- Кириллица не нужна.
- Префиксы: `UIK_` для тулкита, `BEUI_` для модуля нового меню.

## 1. Зачем

Сейчас один пункт настройки описывается в пяти местах: поле в структуре меню, `#define ID_*`, 8–10 строк инициализации с координатами, ветка в `switch` обработчика (`trap_Cvar_SetValue`) и чтение cvar обратно в `SetMenuItems`. Раскладки нет (`y += BIGCHAR_HEIGHT + 2`), хитбоксы задаются вручную, прокрутки, вкладок и тем нет, а любая правка требует пересборки QVM.

Цели:

1. Пункт меню описывается **один раз**, одной строкой C или одной строкой текстового файла.
2. Раскладка, фокус, навигация с клавиатуры и прокрутка работают сами.
3. Внешний вид задаётся темой, которая перечитывается без пересборки.
4. Страницы настроек описываются файлами `.page` и перечитываются командой `ui_reload`.
5. Старое меню доступно без изменений при `be_newMenu 0`. В новом меню экраны, которые ещё не переписаны, открываются из старого кода.

Не цели:

- Unicode, кириллица и локализация.
- HUD и интерфейс внутри игры (cgame).
- Любые изменения движка и новые трапы.
- Переделка вида старого меню.

## 2. Ограничения среды

| Что | Как есть | Следствие |
|---|---|---|
| Память | QVM, без `malloc` | Только статические пулы фиксированного размера (раздел 13) |
| Рисование | `trap_R_SetColor` и `trap_R_DrawStretchPic` (прямоугольник без поворота, s/t) | Всё строится из прямоугольников; скругления через 9-slice, градиенты через текстуры |
| Обрезка | Трапа scissor нет | Обрезка программная, пересчётом s/t (раздел 11.2) |
| Мышь | `UI_MOUSE_EVENT(dx, dy)`, курсор копится в `uis.cursorx/y` | Используем существующий курсор |
| Клавиши | `UI_KEY_EVENT(key, down)`; символы приходят как `key \| K_CHAR_FLAG`; колесо как `K_MWHEELUP/DOWN` | Нужно получать и отпускания клавиш (раздел 4) |
| ESC | При `KEYCATCH_UI` движок передаёт `K_ESCAPE` в ui | ESC обрабатывает тулкит |
| Буфер обмена | Только чтение (`trap_GetClipboardData`) | Вставка есть, копирования нет |
| Описания cvar | Читать описание из движка нельзя | Подсказки берутся из `.page` или из `ui_cvardescriptions.c` |
| Файлы | `trap_FS_GetFileList`, `FS_FOpen/Read/Write` | Темы и страницы ищутся по каталогам |
| Парсер | `trap_PC_LoadSource/ReadToken/SourceFileAndLine` | Темы и страницы разбираются им, ошибки показываются с номером строки |
| Перезагрузка | `ui_restart` в Quake3e нет, `vid_restart` тяжёлый | Своя команда `ui_reload` перечитывает данные без перезапуска VM |

## 3. Модуль be_ui и выбор меню

### 3.1 Один ui.qvm, два меню

Движок загружает только один `ui.qvm`, поэтому оба меню собираются в него вместе:

```
code/
  q3_ui/              старое меню + общие сервисы (без изменений, кроме 3.2)
  be_ui/
    beui_main.c       BEUI_Dispatch: точки входа нового меню
    beui_local.h      подключает ../q3_ui/ui_local.h
    uikit/            тулкит (UIK_*)
      uikit.h
      uik_core.c  uik_draw.c  uik_theme.c  uik_layout.c
      uik_widgets.c  uik_cvar.c  uik_page.c
    screens/          экраны нового меню на C
      beui_mainmenu.c  beui_ingame.c  beui_settings.c  ...
assets/ui/
  themes/default.theme
  pages/*.page
```

Новые исходники добавляются в `UI_SOURCES` в `cmake/basegame_sources.cmake`. `ui_main.c` остаётся первым в списке, потому что `vmMain` должен идти первой функцией QVM.

**Общие сервисы `q3_ui`**, которыми пользуется be_ui и которые не дублируются:

- шрифты и текст (`ui_ospdrawtools.c`);
- разбор цветов (`ui_colorparse.c`) и цветовой пикер (`ui_colorpicker.c`);
- модели игроков (`ui_players.c`);
- `gameinfo` (карты, боты);
- статус серверов;
- таблица cvar (`ui_cvar.h`) и их описания;
- стек меню, курсор и масштаб (`uis`, `ui_atoms.c`).

**Выбор режима:**

- cvar `be_newMenu` добавляется в `ui_cvar.h` с флагами `CVAR_ARCHIVE | CVAR_LATCH` и значением по умолчанию `1`;
- в `UI_INIT` значение читается **один раз** в статическую переменную `beui_active`, дальше в течение жизни VM оно не меняется;
- смена значения применяется после `vid_restart`, который перезапускает ui-VM.

**Переключатель в обоих меню:**

- **в старом** — пункт `NEW MENU OFF` / `NEW MENU ON` в экране SETUP (`ui_setup.c`), первым, над `PLAYER`. Это такой же текстовый пункт, как соседние. Клик ставит `be_newMenu 1` и открывает `UI_ConfirmMenu` «Restart UI now?»; «Yes» выполняет `vid_restart`, «No» оставляет изменение до следующего запуска. Высота меню (`totalMenuHeight`) пересчитывается с учётом нового пункта;
- **в новом** — «Classic menu» в настройках интерфейса, то же поведение с `be_newMenu 0`.

### 3.2 Точки изменения в q3_ui

При `be_newMenu 0` все изменения ниже ничего не делают: старое меню работает и выглядит как раньше.

| Файл | Изменение |
|---|---|
| `ui_cvar.h` | Строка `be_newMenu` |
| `ui_main.c` | В `vmMain`: после `UI_Init()` вызвать `BEUI_Init()`, который выставляет `beui_active`; если он включён, команды, кроме `UI_GETAPIVERSION` и `UI_INIT`, сначала идут в `BEUI_Dispatch`, а необработанные — в старый `switch` |
| `ui_menu.c`, `ui_ingame.c` | В начале `UI_MainMenu()` и `UI_InGameMenu()`: если `beui_active`, открыть экран нового меню и выйти. Так старые экраны, вызывающие главное меню напрямую (3 места), попадают в новое |
| `ui_ospdrawtools.c` | 13 прямых вызовов `trap_R_DrawStretchPic` заменяются на `UI_OSPDrawPic`, которая учитывает обрезку UIKit (раздел 11.2) |
| `ui_setup.c` | Пункт `NEW MENU` над `PLAYER` (раздел 3.1) |

### 3.3 BEUI_Dispatch

| Команда | Новое меню |
|---|---|
| `UI_INIT` | `UI_Init()` целиком (общие сервисы и кэш старых меню нужны для запасных экранов), затем `BEUI_Init()`: тема, страницы, команды |
| `UI_SHUTDOWN` | `BEUI_Shutdown()`, затем `UI_Shutdown()` |
| `UI_KEY_EVENT` | Если наверху стека экран UIKit — `UIK_KeyEvent` (нажатия **и** отпускания), иначе `UI_KeyEvent` |
| `UI_MOUSE_EVENT` | Всегда `UI_MouseEvent`: он двигает общий курсор; у экрана UIKit нет пунктов, поэтому проверка областей ничего не делает |
| `UI_REFRESH` | `UI_Refresh`: фон, `activemenu->draw` (у экрана UIKit это вызов тулкита) и курсор |
| `UI_SET_ACTIVE_MENU` | Старый `UI_SetActiveMenu`. Он вызывает `UI_MainMenu()` / `UI_InGameMenu()`, а те при `beui_active` открывают новые экраны. Так же работают проверка CD-ключа и экран `com_errorMessage`, которые идут в `UI_MainMenu` до перенаправления |
| `UI_CONSOLE_COMMAND` | С этапа 1: сначала команды be_ui (`ui_reload`, `ui_page`, `uik_dump`), затем `UI_ConsoleCommand`. На этапе 0 — только старый код |
| `UI_IS_FULLSCREEN` | Старая функция |
| `UI_DRAW_CONNECT_SCREEN` | `BEUI_ConnectDraw` (`beui_connect.c`); с загрузки ту же панель рисует cgame (`cg_loadscreen.c`, общий код `be_ui/shared/be_loadscreen.c`). Подсказки — `assets/ui/be_tips.txt` |

Отпускания клавиш маршрутизирует `BEUI_Dispatch`, поэтому `UI_KeyEvent` в q3_ui не меняется. На этапе 0 `BEUI_Dispatch` перехватывает только `UI_KEY_EVENT` (когда наверху экран UIKit) и `UI_SHUTDOWN`; всё остальное возвращает старому `vmMain`.

### 3.4 Слои тулкита

```
 ┌─────────────────────────────────────────────────────────────┐
 │ be_ui/screens (главное, в игре, браузер…)     │ .page-файлы │
 ├───────────────────────────────────────────────┴─────────────┤
 │ uik_page.c    загрузка .page, поиск, условия showif         │
 │ uik_cvar.c    виджеты, привязанные к cvar; отложенное apply │
 ├─────────────────────────────────────────────────────────────┤
 │ uik_widgets.c button, checkbox, slider, combo, input, table │
 │ uik_layout.c  окна, строки, колонки, скролл, вкладки        │
 │ uik_core.c    кадр, ввод, ID, состояние, фокус, попапы      │
 │ uik_theme.c   тема: цвета, размеры, шрифты, панели          │
 │ uik_draw.c    примитивы с обрезкой, текст, 9-slice          │
 ├─────────────────────────────────────────────────────────────┤
 │ q3_ui: ui_atoms.c (стек, курсор, масштаб), ui_ospdrawtools  │
 └─────────────────────────────────────────────────────────────┘
```

Публичный префикс тулкита `UIK_`, внутренний `uik_`. Модуль меню — `BEUI_`.

## 4. Кадр и ввод

Модель immediate-mode: каждый кадр экран заново вызывает функции виджетов. Виджет сразу рисует себя и возвращает результат взаимодействия.

```c
void     UIK_BeginFrame(int realtime);     /* из UI_Refresh перед draw активного экрана */
void     UIK_EndFrame(void);               /* попапы, подсказки, отладка, курсор */
qboolean UIK_KeyEvent(int key, qboolean down);  /* qtrue — событие поглощено */
```

Состояние ввода за кадр (`uikInput_t`):

- `mouseX/mouseY` берутся из `uis.cursorx/cursory`, это виртуальные координаты 640×480;
- `mouseDown`, `mousePressed`, `mouseReleased` для `K_MOUSE1` и `K_MOUSE2`;
- `wheel` копит события `K_MWHEELUP/DOWN` (+1 / −1);
- очередь символов (до 32 за кадр) для полей ввода;
- нажатые за кадр клавиши навигации: стрелки, Tab, Enter, ESC, Home/End, PgUp/PgDn, Backspace/Delete;
- модификаторы: `trap_Key_IsDown(K_CTRL / K_SHIFT / K_ALT)`.

**Отпускания клавиш.** `UI_KeyEvent` в q3_ui выходит при `!down`, а без отпусканий не работает перетаскивание слайдеров и скроллбаров. Поэтому для экранов UIKit события в `UIK_KeyEvent` передаёт сам `BEUI_Dispatch` (раздел 3.3), минуя `UI_KeyEvent`.

## 5. Идентификаторы и состояние

- **ID виджета.** `uikId_t` — 32-битный FNV-1a от метки и стека ID. Видимая часть метки — всё до `##`: при `"Apply##video"` показывается `Apply`, а ID считается от всей строки.
- **Стек ID.** `UIK_PushId(const char*)`, `UIK_PushIdInt(int)`, `UIK_PopId()`, глубина до 16. Нужен для строк таблиц и повторяющихся блоков.
- **Кэш состояния.** Таблица из 256 записей `{ id, lastFrame, hoverT, activeT, scrollY, flags }`. Запись создаётся при первом обращении. Если виджет не появлялся 120 кадров, его запись можно занять другим.
- **Активные ID.** `hotId` — виджет под курсором; `activeId` — захвативший мышь (нажатие или перетаскивание), держит ввод до отпускания; `focusId` — фокус клавиатуры.

## 6. Координаты и раскладка

**Координаты.** Виртуальная сетка 640×480, как в остальном q3_ui. Перевод в пиксели делает существующий `uis.scale/biasX/biasY`. Якоря считаются от `uis.screenXmin..screenXmax`, поэтому на широком экране окна прижимаются к реальным краям.

```c
typedef enum {
	UIK_ANCHOR_TL, UIK_ANCHOR_T,  UIK_ANCHOR_TR,
	UIK_ANCHOR_L,  UIK_ANCHOR_C,  UIK_ANCHOR_R,
	UIK_ANCHOR_BL, UIK_ANCHOR_B,  UIK_ANCHOR_BR,
	UIK_ANCHOR_FILL
} uikAnchor_t;
```

**Окна:**

```c
qboolean UIK_BeginWindow(const char* title, uikAnchor_t anchor, float w, float h, int flags);
void     UIK_EndWindow(void);
void     UIK_SetNextWindowOffset(float dx, float dy);
```

- `w`/`h` больше нуля задают размер в виртуальных единицах.
- `h = 0` означает авто-высоту по содержимому прошлого кадра. На первом кадре окно рисуется прозрачным, чтобы не было скачка.
- `flags`: `UIK_WF_NOTITLE`, `UIK_WF_NOBG`, `UIK_WF_SCROLL` (прокрутка, если содержимое не влезает).

**Курсор раскладки.** По умолчанию элементы идут сверху вниз на ширину окна минус `padding`.

```c
void  UIK_SameLine(float spacing);                    /* следующий элемент — в ту же строку */
void  UIK_Spacing(float h);
void  UIK_Separator(void);
void  UIK_BeginColumns(int count, const float* weights); /* NULL — равные доли */
void  UIK_NextColumn(void);
void  UIK_EndColumns(void);
float UIK_AvailWidth(void);
```

**Строка свойства** — основной элемент страниц настроек. Слева метка шириной `theme.labelWidth`, справа контрол на оставшуюся ширину. Все `UIK_Cvar*` и большинство виджетов с меткой используют её по умолчанию. Флаг `UIK_NOLABEL` отключает метку.

**Секции и вкладки:**

```c
qboolean UIK_BeginSection(const char* title, int flags); /* UIK_SF_COLLAPSIBLE, UIK_SF_CLOSED */
void     UIK_EndSection(void);
qboolean UIK_Tabs(const char* id, const char** names, int count, int* current);
```

**Прокрутка:**

```c
void UIK_BeginScroll(const char* id, float h);  /* h = 0 — до низа окна */
void UIK_EndScroll(void);
```

- Колесо прокручивает область под курсором.
- Скроллбар можно тянуть мышью.
- Фокус клавиатуры за краем области прокручивает её к себе.
- Содержимое обрезается (раздел 11.2).

## 7. Виджеты

Виджет, который меняет значение, возвращает `qtrue` в кадре изменения. Кнопки возвращают `qtrue` в кадре нажатия.

| Функция | Поведение |
|---|---|
| `void UIK_Label(const char* text)` | Текст с цветовыми кодами `^N` |
| `void UIK_TextWrapped(const char* text)` | Перенос по ширине (через `UI_OSPTextFitLineWidth640`) |
| `void UIK_Image(qhandle_t shader, float w, float h)` | Картинка |
| `qboolean UIK_Button(const char* label)` | Mouse1 по отпусканию над кнопкой или Enter в фокусе |
| `qboolean UIK_Checkbox(const char* label, qboolean* v)` | Клик, Enter, ←/→ |
| `qboolean UIK_SliderFloat(const char* label, float* v, float min, float max, float step, const char* fmt)` | Перетаскивание, ←/→ на `step`, Ctrl+клик — ввод числа |
| `qboolean UIK_SliderInt(const char* label, int* v, int min, int max)` | То же для целых |
| `qboolean UIK_Combo(const char* label, int* idx, const char** items, int count)` | Выпадающий список; ←/→ листают без открытия |
| `qboolean UIK_InputText(const char* label, char* buf, int size, int flags)` | Курсор, выделение Shift+стрелки, Ctrl+V, Home/End; флаги `UIK_IF_NUMERIC`, `UIK_IF_UPPER`, `UIK_IF_PASSWORD` |
| `qboolean UIK_KeyBind(const char* label, const char* command)` | Показывает до двух клавиш; Enter или клик — захват, ESC — отмена, Backspace — снять бинд; `trap_Key_GetBindingBuf/SetBinding` |
| `qboolean UIK_ColorEdit(const char* label, char* buf, int size)` | Образец цвета; клик открывает существующий `ui_colorpicker` в попапе |
| `qboolean UIK_FontPicker(const char* label, int* fontIndex)` | Список из `UI_GetFontCount/UI_GetFontName` с превью |
| `void UIK_ModelPreview(float w, float h, const char* model, const char* skin)` | Обёртка над `ui_players.c` |
| `void UIK_ProgressBar(float frac, const char* overlay)` | Загрузки, пинг |

**Таблица с виртуальными строками** для браузера серверов (до 4096 строк), демок и файлов:

```c
typedef struct {
	const char* title;
	float       weight;      /* доля ширины */
	int         flags;       /* UIK_COL_SORTABLE, UIK_COL_RIGHT, UIK_COL_CENTER */
} uikColumn_t;

typedef void (*uikRowFn_t)(int row, int column, float x, float y, float w, float h, void* user);

/* Возвращает qtrue, если сменился выбор, сортировка или был двойной клик. */
qboolean UIK_Table(const char* id, const uikColumn_t* cols, int numCols,
                   int rowCount, float rowH, uikRowFn_t drawCell, void* user,
                   uikTableState_t* state);  /* selected, sortColumn, sortDesc, activated */
```

- Рисуются только видимые строки.
- Сортирует вызывающий код по `state->sortColumn` и `state->sortDesc`.
- ↑/↓/PgUp/PgDn/Home/End двигают выбор, Enter или двойной клик ставят `activated`.

**Подсказки:**

- `UIK_SetNextTooltip(const char* text)` задаёт подсказку следующему виджету.
- Подсказка появляется после 500 мс наведения или сразу при фокусе с клавиатуры. Внизу окна есть полоса статуса, которая показывает подсказку элемента в фокусе (замена старому `statusbar`).

**Попапы и модальные окна** (до 4 одновременно):

```c
void     UIK_OpenPopup(const char* id);
qboolean UIK_BeginPopupModal(const char* id, const char* title);
void     UIK_EndPopup(void);
void     UIK_ClosePopup(void);
int      UIK_Confirm(const char* id, const char* text);  /* UIK_CONFIRM_NONE / YES / NO */
```

Модальный попап забирает весь ввод, ESC закрывает верхний попап.

## 8. Виджеты, привязанные к cvar

Виджет сам читает cvar каждый кадр через `trap_Cvar_VariableStringBuffer` / `VariableValue` и пишет при изменении. Своего хранилища значений у экрана нет.

```c
qboolean UIK_CvarCheckbox(const char* label, const char* cvar, int flags);
qboolean UIK_CvarSlider  (const char* label, const char* cvar, float min, float max, float step, int flags);
qboolean UIK_CvarCombo   (const char* label, const char* cvar,
                          const char** values, const char** names, int count, int flags);
qboolean UIK_CvarInput   (const char* label, const char* cvar, int flags);
qboolean UIK_CvarColor   (const char* label, const char* cvar, int flags);
qboolean UIK_CvarFont    (const char* label, const char* cvar, int flags);
```

`UIK_CvarCombo` сопоставляет пункт значению строкой: `values[i]` записывается в cvar. Значения могут идти не подряд (`"0" "1" "3"`), строки тоже допустимы. Если текущее значение не входит в список, показывается `Custom (<значение>)`.

Флаги:

| Флаг | Смысл |
|---|---|
| `UIK_CVF_INVERT` | Checkbox пишет `!value` (пример: `r_fastsky` при «High Quality Sky») |
| `UIK_CVF_DEFERRED` | Значение копится в списке отложенных и применяется кнопкой Apply |
| `UIK_CVF_LATCH` | Значок «нужен vid_restart»; при Apply выполняется `vid_restart` |
| `UIK_CVF_INT` | Слайдер округляет и пишет целое |
| `UIK_CVF_NORESET` | Скрыть сброс к значению по умолчанию |

**Сброс.** Mouse2 по строке или кнопка `↺`, которая появляется, когда значение отличается от значения по умолчанию, вызывает `trap_Cvar_Reset`. Значение по умолчанию берётся из `.page` (`default`); если его нет, кнопка не показывается, потому что трап для чтения значения по умолчанию отсутствует.

**Отложенные изменения** (до 64 записей `{ cvar, value }`):

```c
int      UIK_PendingCount(void);
qboolean UIK_PendingNeedsRestart(void);
void     UIK_ApplyPending(void);   /* trap_Cvar_Set по всем; vid_restart, если был LATCH */
void     UIK_RevertPending(void);
```

- Отложенный виджет показывает ожидающее значение с маркером.
- При закрытии экрана с несохранёнными изменениями появляется `UIK_Confirm` «Apply / Discard».

**Подсказка cvar**: сначала `tooltip` из `.page`, затем `uiCvarDescriptionTable`.

## 9. Экраны и стек меню

```c
typedef struct uikScreen_s {
	const char* name;
	void (*init)(void);       /* необязательно; при каждом push */
	void (*draw)(void);       /* обязательно; вызовы UIK_* */
	void (*shutdown)(void);   /* необязательно; при UIK_PopScreen */
	qboolean (*key)(int key, qboolean down); /* необязательно; низкоуровневый хук клавиш */
	int  flags;               /* UIK_SCR_FULLSCREEN, UIK_SCR_SHOWLOGO */
} uikScreen_t;

void UIK_PushScreen(const uikScreen_t* screen);
void UIK_PopScreen(void);
```

**Общий стек меню.** Экраны UIKit и старые меню живут в одном стеке `uis.stack`:

- `UIK_PushScreen` берёт из пула (`MAX_MENUDEPTH` = 8 штук) обёртку `menuframework_s` с `nitems = 0`. В ней `draw` = `uik_ShimDraw`, `key` = `uik_ShimKey`, а `fullscreen` и `showlogo` берутся из `flags`. Затем вызывается обычный `UI_PushMenu`.
- Экран UIKit распознаётся по адресу обёртки: указатель попадает в пул be_ui. Поле в `menuframework_s` не добавляется.
- Новый экран может открыть старое меню, которое ещё не переписано, обычным вызовом (`UI_ControlsMenu()`, `UI_ArenaServersMenu()` …). Его «Back» (`UI_PopMenu`) возвращает на экран UIKit.
- Цикл проверки пунктов в `UI_MouseEvent` для обёртки ничего не делает, потому что `nitems = 0`.

**Запасные экраны.** Пока экран не переписан, пункт нового меню открывает старый. Таблица соответствия лежит в `beui_main.c`, и при переносе экрана меняется одна строка.

**Навигация с клавиатуры:**

- Порядок фокуса совпадает с порядком рисования прошлого кадра (до 256 элементов на кадр).
- ↑/↓ и Tab/Shift+Tab переходят к предыдущему или следующему элементу; Enter активирует.
- ←/→ меняют значение у checkbox, slider и combo.
- ESC закрывает по порядку: верхний попап, выпадающий список, режим захвата клавиши, экран (`UIK_PopScreen`). Если в стеке остался один экран, ESC обрабатывается как в старом коде: закрыть меню в игре.

**Звуки** — существующие `menu_move_sound`, `menu_in_sound`, `menu_out_sound`, `menu_buzz_sound`, когда меняются фокус, активация и значения.

## 10. Тема

Тема лежит в файле `ui/themes/<name>.theme` и разбирается `PC_*`. Выбор: cvar `ui_theme` (по умолчанию `default`). Перечитывание: `ui_reload`.

```
theme "Default" {
	// цвета: r g b a, строка цвета через ui_colorparse ("#f2c94c", "yellow"), или cvar
	color text          1 1 1 1
	color textDim       0.7 0.7 0.7 1
	color accent        cvar ui_themeColor
	color accent2       cvar ui_themeColor2
	color select        cvar ui_selectionColor
	color windowBg      0 0 0 0.75
	color rowHover      1 1 1 0.08
	color danger        "#e05050"

	metric padding      8
	metric spacing      4
	metric rowHeight    16
	metric labelWidth   0.45     // доля ширины окна, если < 1
	metric scrollbar    6
	metric animMs       120

	font title          "qlhandelgothic" 14
	font body           "qlhandelgothic" 10
	font small          "qlhandelgothic" 8
	font mono           "numbers"        10

	panel window        "gfx/uik/panel"   8 8 8 8   // шейдер и границы 9-slice
	panel button        "gfx/uik/button"  4 4 4 4
	image check_on      "gfx/uik/check_on"
	image check_off     "gfx/uik/check_off"
	image arrow_down    "gfx/uik/arrow_down"
}
```

**Правила темы:**

- Цвет через `cvar` перечитывается каждый кадр, поэтому `ui_themeColor` и соседние продолжают работать.
- Шрифт задаётся именем из `fonts.cfg` или TTF и разрешается через `UI_FontIndexFromName`.
- Неизвестный ключ — предупреждение с `файл:строка`; отсутствующий ключ берёт значение из встроенной темы по умолчанию (зашита в `uik_theme.c`, так что UI работает и без файлов).
- Если панель не указана, рисуется прямоугольник `UIK_DrawRect` и рамка `UI_OSPDrawFrame`.
- В комплекте одна тема `default`. Классический вид не нужен как тема, его даёт `be_newMenu 0`.

## 11. Отрисовка

### 11.1 Примитивы

```c
void  UIK_DrawRect(float x, float y, float w, float h, const vec4_t color);
void  UIK_DrawFrame(float x, float y, float w, float h, float thickness, const vec4_t color);
void  UIK_DrawPanel(const uikPanel_t* panel, float x, float y, float w, float h, const vec4_t color);
void  UIK_DrawImage(qhandle_t shader, float x, float y, float w, float h, const vec4_t color);
void  UIK_DrawText(int fontRole, float x, float y, float maxW, int align, const vec4_t color, const char* text);
float UIK_TextWidth(int fontRole, const char* text);
```

- Все координаты виртуальные.
- `UIK_DrawText` поддерживает выравнивание L/C/R, многоточие при `maxW > 0` и цветовые коды.
- Текст рисуется через `UI_OSPDrawStringNew`, ширина считается через `UI_OSPCharWidth640`.
- 9-slice собирается из 9 вызовов `DrawStretchPic` с разными s/t.
- Скругления и тени лежат в текстуре панели, градиенты — в отдельной растягиваемой текстуре.

### 11.2 Обрезка

- Стек прямоугольников обрезки глубиной до 8. Каждый новый прямоугольник пересекается с текущим.
- Сама обрезка живёт в общем коде `ui_ospdrawtools.c` (сделано на этапе 0): `UI_SetDrawClip(x0, y0, x1, y1)` в пикселях, `UI_ClearDrawClip()` и `UI_OSPDrawPic`. Если прямоугольник частично выходит за обрезку, `UI_OSPDrawPic` сдвигает его координаты и s/t пропорционально; если полностью вне её — вызов пропускается.
- Все 13 прямых вызовов `trap_R_DrawStretchPic` в `ui_ospdrawtools.c` (рамки, фон строки, глифы) переведены на `UI_OSPDrawPic`, поэтому текст режется вместе с остальным.
- Примитивы be_ui (`uik_draw.c`) тоже рисуют только через `UI_OSPDrawPic`. Стек обрезки UIKit пересекает прямоугольники и выставляет верхний через `UI_SetDrawClip`.
- Хук `key` в `uikScreen_t` нужен заглушкам этапа 0. С этапа 1 ввод сначала разбирает ядро тулкита, и хук получает только то, что ядро не взяло.
- `ui_atoms.c` и `ui_connect.c` не меняются: be_ui рисует прямоугольники и картинки своими примитивами.
- Обернуть сам трап в `ui_syscalls.c` нельзя: в QVM-сборке он идёт через `ui_syscalls.asm`, минуя C.
- При `be_newMenu 0` стек обрезки всегда пуст, поэтому старое меню рисуется как раньше.

### 11.3 Анимация

- `hoverT` и `activeT` в кэше состояния плавно идут к 0 или 1 за `theme.animMs` по разнице `uis.realtime`.
- Виджеты смешивают цвета через `hoverT`.
- Окна при открытии проявляются из прозрачности за `animMs`.

## 12. Страницы `.page`

Файлы `ui/pages/*.page` находятся через `trap_FS_GetFileList`, разбираются `PC_*` при инициализации UI и по `ui_reload`.

```
page options_game {
	title "Game Options"

	section "Visuals" {
		checkbox cg_simpleItems     "Simple Items"      tooltip "Flat item icons instead of models"
		checkbox r_fastsky          "High Quality Sky"  invert
		slider   cg_fov             "Field of View"     90 130 1  int default 90
		combo    cg_drawTeamOverlay "Team Overlay" {
			"0" "Off"
			"1" "Upper Right"
			"2" "Lower Right"
			"3" "Lower Left"
		}
		color    ch_crosshairActionColor "Crosshair Hit Color"
		font     cg_chatWindowfont  "Chat Font"
	}

	section "Video" collapsed {
		combo    r_mode "Resolution" { "-2" "Desktop" "-1" "Custom" } deferred latch
		slider   r_gamma "Gamma" 0.5 2.0 0.05 deferred
	}

	section "Controls" {
		keybind  "+attack"  "Attack"
		keybind  "+zoom"    "Zoom"
	}

	section "SuperHUD" showif "cg_shud != 0" {
		checkbox cg_shudChatEnable "SuperHUD Chat"
		button   "Next HUD"    exec "hudnext"
		page     "SuperHUD..." open shud_configs      // переход на другую страницу или C-экран
		text     "^3Some options require vid_restart"
	}
}
```

**Грамматика.** Строка — это `<тип> <аргументы> [атрибуты]`.

| Тип | Аргументы |
|---|---|
| `checkbox` | `cvar label` |
| `slider` | `cvar label min max step` |
| `combo` | `cvar label { value name ... }` |
| `input` | `cvar label` |
| `color` | `cvar label` |
| `font` | `cvar label` |
| `keybind` | `command label` |
| `button` | `label exec "<команда>"` |
| `page` | `label open <имя страницы или C-экрана>` |
| `text` | `"строка"` |
| `separator` | — |

Атрибуты: `tooltip "…"`, `default <v>`, `invert`, `int`, `deferred`, `latch`, `showif "<cvar> <op> <value>"`, `enableif "…"`. Операторы: `== != < > <= >=`. Секция принимает `collapsed` и `showif`.

**Хранение.** Страницы живут в статическом пуле (раздел 13): строки интернируются, элементы лежат массивом. `ui_reload` сбрасывает пул целиком и разбирает всё заново.

**Ошибки** не роняют UI:

- в консоль пишется `ui/pages/x.page:12: unknown widget 'slidr'`;
- на странице вместо строки показывается красная строка с той же ошибкой;
- остальная страница работает.

**Открытие:**

- из консоли — `ui_page <имя>`;
- из C — `UIK_OpenPage("options_game")`;
- из старого меню — `UIK_OpenPage` в обработчике кнопки.

**Встраивание в C-экран:** `UIK_DrawPageBody("options_game")` рисует секции страницы внутри текущего окна. Так C-экран может смешивать свои виджеты со страницей.

**Поиск.** Поле `Search` в окне настроек ищет подстроку в label, cvar и tooltip по всем загруженным страницам. Результаты показываются списком строк свойств с подписью страницы, и их можно менять прямо в списке.

## 13. Лимиты и память

| Ресурс | Лимит |
|---|---|
| Записи кэша состояния | 256 |
| Фокусируемые элементы за кадр | 256 |
| Глубина стека ID | 16 |
| Глубина стека обрезки | 8 |
| Открытые окна за кадр | 8 |
| Попапы одновременно | 4 |
| Экраны в стеке | 8 (`MAX_MENUDEPTH`) |
| Отложенные изменения | 64 |
| Страницы | 64 |
| Элементы на странице | 512 |
| Пул страниц (строки и элементы) | 64 КБ |

При переполнении в консоль пишется одно предупреждение за кадр и лишнее отбрасывается. `Com_Error` не вызывается.

QVM-правила: никаких `malloc` и `double`, строки только через `Q_strncpyz/Q_strcat`, без глубокой рекурсии, форматирование через `va()` и `Com_sprintf`.

## 14. Отладка

| Средство | Что делает |
|---|---|
| `uik_debug 1` | Рамки всех виджетов и окон |
| `uik_debug 2` | Плюс ID, `hot`, `active` и `focus` под курсором |
| `uik_debug 3` | Плюс области обрезки и прокрутки |
| `uik_dump` | Список фокуса прошлого кадра и заполненность пулов в консоль |
| `ui_reload` | Перечитать темы и страницы без `vid_restart` |
| `ui_page <имя>` | Открыть страницу из консоли |
| Сборка DLL | Точки останова в отладчике (`build-mingw-debug`) |

**Ручная регрессия:**

- Скрипт `tools/uik_shots.cfg` открывает каждую страницу и делает `screenshot` при 4:3 и 16:9.
- Снимки сравниваются глазами до и после изменения.

## 15. Этапы

| Этап | Содержание | Готово, когда |
|---|---|---|
| 0. Каркас | Каталог `code/be_ui/`, сборка в CMake, `be_newMenu`, `BEUI_Dispatch`, правки из раздела 3.2, пустые главный экран и меню в игре, переключатель в старом меню | При `be_newMenu 0` старое меню без изменений; при `1` после `vid_restart` открывается новый главный экран, а все его пункты ведут в старые экраны |
| 1. Ядро | `uik_core`, `uik_draw`, `uik_theme`, `uik_layout`; Label, Button, Checkbox, Slider, Combo; привязка к cvar; встроенная тема; главный экран и меню в игре | Game Options переписана на UIKit; все cvar работают; управление мышью и клавиатурой; 4:3 и 16:9 |
| 2. Страницы | `uik_page`, поиск, `showif`, отложенные изменения, файлы тем | Game Options перенесена в `.page`; Options, Sound, Network, Display и Video перенесены, Video — с Apply и `vid_restart` |
| 3. Сложные экраны | Table, InputText, KeyBind, ColorEdit, FontPicker, ModelPreview, попапы | Controls, Player Settings, браузер серверов, демки |
| 4. Доводка | Остальные экраны по желанию (одиночная игра, голосования, экран подключения) | В новом меню не остаётся переходов в старые экраны, кроме тех, которые решено оставить |

Старое меню не удаляется ни на одном этапе.

Оценка ядра этапов 0–1: 2–3 тыс. строк.

## 16. Открытые вопросы

Открытых вопросов нет.

Закрыто:

- движок не меняется;
- старое меню сохраняется через `be_newMenu` (выбор при запуске, смена через `vid_restart`);
- кириллица не нужна;
- префиксы `UIK_` и `BEUI_`;
- новое меню — отдельный модуль `code/be_ui/`;
- геймпад пока не поддерживается, только мышь и клавиатура;
- переключатель в старом меню — `NEW MENU` в SETUP над `PLAYER`;
- главный экран: Play (браузер серверов), Demos, Settings, Player, Mods, Quit; в игре: Resume, Team, Vote, Settings, Disconnect;
- экран выбора конфига SuperHUD (`ui_superhudconfig.c`) — обычный экран-список файлов `hud/*.cfg` в меню, с самим HUD не связан. Переносится на этапе 3 вместе с другими списками (демки), до этого открывается старый.
