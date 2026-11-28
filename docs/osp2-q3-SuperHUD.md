# SuperHUD

Сделан на основе документации к [CPMA SuperHud](https://playmorepromode.com/guides/cpma-super-hud), но отличается от него.

Конфигурация худа сохранена в текстовых файлах, расположенных в каталоге `./osp/hud/`. Файлы должны иметь расширение `.cfg`.

Команды для управления: `cg_shud, ch_file, reloadHUD`, подробнее в `commands.md`.

## Редактор

В новом меню (`be_newMenu 1`): меню в игре, SUPERHUD, EDIT, или команда `shudedit` в консоли. Правится активный конфиг (`ch_file`).

- Меняется текст самого файла: комментарии, `exec` и всё, чего редактор не знает, остаётся как было.
- Встроенный HUD (из pk3) сохраняется под именем `<имя>_user`, свой конфиг переписывается, прежний остаётся в `.cfg.bak`.
- Галочка у элемента в списке закомментирует его (`#`) или вернёт.
- Несохранённое хранится в `hud/be_edit.dat`; после `vid_restart` или смены карты EDIT предложит его восстановить.
- F1 в редакторе: клавиши.


## Синтаксис

Синтаксис аналогичен синтаксису CPMA:

```

ELEMENT
{
    ELEMENT_COMMAND VALUE #комментарий
    ELEMENT_COMMAND VALUE
}

# комментарий
ELEMENT { ELEMENT_COMMAND VALUE; ELEMENT_COMMAND VALUE; }

```

## Элементы

Элемент - базовая часть худа. Элементы отрисовываются в порядке указанном в таблице. 

| Элемент                       | Краткое описание                                             |
|-------------------------------|--------------------------------------------------------------|
| !DEFAULT                      | Дефолтные команды.                                           |
| exec / execute                | Выполнение консольных команд при загрузке конфига.           |
| grid                          | Вывод сетка для выравнивания                                 |
| PreDecorate                   | Отрисовка разделителей и т.п.                                |
| AmmoMessage                   | Сообщение Low ammo/Out of ammo.                              |
| AttackerIcon                  | Иконка последнего кто вас атаковал                           |
| AttackerName                  | Ник последнего кто вас атаковал                              |
| Chat1 - Chat16                | Строки чата. Сообщение появляется сначала в Chat1.           |
| FlagStatus_NME                | Статус флага вражеской команды.                              |
| FlagStatus_OWN                | Статус флага своей команды.                                  |
| FlagStatus_CARRY              | Иконка несомого флага (опц. своя через image).               |
| FollowMessage                 | Сообщение "Following PlayerName".                            |
| FPS                           | Счетчик FPS.                                                 |
| FragMessage                   | Сообщение о полученном фраге.                                |
| Announcer                     | Слова диктора текстом: 4 последние фразы (cg_announcerText). direction B - новая снизу (по умолчанию), T - новая сверху. |
| KillConfirm                   | Kill Confirm: "Kill confirmed" / "Kill returned".            |
| GameTime                      | Игровое время.                                               |
| ItemPickup                    | Название подобранного итема и игровое время.                 |
| ItemPickupIcon                | Изображение подобранного итема.                              |
| LocalTime                     | Реальное время.                                              |
| LocalDate                     | Реальная дата.                                               |
| Name_NME                      | Имя врага или вражеской команды.                             |
| Name_OWN                      | Свое имя или имя команды.                                    |
| NetGraph                      | Лагометр.                                                    |
| NetGraphPing                  | Ping.                                                        |
| Obituary1 - Obituary8         | Некролог (сообщения о смертях)                               |
| PlayerSpeed                   | Скорость игрока.                                             |
| Powerup1_icon - Powerup8_icon | Иконка поверапа.                                             |
| Powerup1_time - Powerup8_time | Оставшееся время действия поверапа.                          |
| RankMessage                   | Ранг в таблице. Видно при получении фрага.                   |
| Score_Limit                   | Лимит очков.                                                 |
| Timelimit                     | Лимит времени матча (минуты).                                |
| Score_NME                     | Очки врага/команды или лидирующего игрока.                   |
| Score_OWN                     | Собственные очки или очки своей команды.                     |
| Specmessage                   | Сообщение SPECTATOR.                                         |
| Spectators                    | Ники наблюдателей за вами/наблюдаемым                        |
| Spectator_ItemSpawns          | Таймеры респавна предметов (спек).                           |
| Spectator_ItemSpawnsRed       | Таймеры респавна предметов красной стороны (спек).           |
| Spectator_ItemSpawnsBlue      | Таймеры респавна предметов синей стороны (спек).             |
| Spectator_ItemPickups1 - 8    | Лента подборов предметов (спек).                             |
| StatusBar_ArmorBar            | Полоска брони.                                               |
| StatusBar_ArmorCount          | Счетчик брони.                                               |
| StatusBar_ArmorIcon           | Иконка брони.                                                |
| StatusBar_AmmoBar             | Полоска количество патронов.                                 |
| StatusBar_AmmoCount           | Счетчик патронов.                                            |
| StatusBar_AmmoIcon            | Иконка патронов.                                             |
| StatusBar_HealthBar           | Полоска здоровья.                                            |
| StatusBar_HealthCount         | Счетчик здоровья.                                            |
| StatusBar_HealthIcon          | Иконка здоровья.                                             |
| TargetName                    | Имя игрока в прицеле.                                        |
| TargetStatus                  | Здоровье/броня тиммейта под прицелом (текст).                |
| TargetStatusBar               | Здоровье/броня тиммейта под прицелом (полоска).              |
| TeamCount_NME                 | Количество живых игроков во вражеской команде (только фриз). |
| TeamCount_OWN                 | Количество живых игроков в своей команде (только фриз).      |
| Team1-Team16                  | Тимоверлей.                                                  |
| TeamTask1 - TeamTask8         | Строки тимтасков (командных задач).                          |
| tempAcc_current               | Временная точность LG. Текущая                               |
| tempAcc_icon                  | Иконка для временной точности LG                             |
| VoteMessageWorld              | Строка голосования.                                          |
| WeaponList                    | Список доступного оружия.                                    |
| RewardIcons                   | Изображение полученной медали.                               |
| RewardNumbers                 | Счетчик полученных медалей.                                  |
| PostDecorate                  | Отрисовка разделителей и т.п.                                |
| WarmupInfo                    | Обратный отсчет/"waiting for players".                       |
| GameType                      | Режим игры(только во время warmup).                          |
| Location                      | Сообщение с названием локации при ее изменении.              |
| CurrentWeaponStats            | Точность для оружия (cg_shud_currentWeapons)                 |
| CurrentWeaponStats_icon       | Иконка для точности оружия                                   |
| weaponStats_##                | Точности для выбранного оружия (MG,SG,GL,RL,LG,PG,RG)        |
| weaponStats_##_icon           | Иконка для точности выбранного оружия                        |
| playerStats_DG                | Количество нанесённого урона                                 |
| playerStats_DR                | Количество полученного урона                                 |
| playerStats_DG_icon           | Иконка для количества нанесённого урона                      |
| playerStats_DR_icon           | Иконка для количества полученного урона                      |
| playerStats_damage_ratio      | Коэфициент урона                                             |
| player_name                   | Имя игрока                                                   |
| recordingdemo                 | Индикатор записи демо (REC).                                 |
| roundwarmup_text              | Текст разминки раунда                                        |
| roundwarmup_time              | Таймер до начала раунда                                      |
| roundwarmup_fight             | Начало раунда                                                |
| laststanding                  | Последний живой в команде                                    |
| thaw_own                      | Свой % разморозки, пока заморожен                            |
| thaw_freezing                 | % разморозки другого                                         |
| thaw_own_bar                  | Полоска своего % разморозки                                  |
| thaw_freezing_bar             | Полоска % разморозки другого                                 |


## Команды


| Команда       | Значения       | Краткое описание                                          |
|---------------|----------------|-----------------------------------------------------------|
| AlignH        | L/C/R          | Выравнивание по горизонтали лево/центр/право              |
| AlignV        | T/C/B          | Выравнивание по вертикали верх/центр/низ                  |
| BgColor       | r g b a        | Цвет фона.                                                |
| BgColor2      | r g b a        | Второстепенный цвет фона.                                 |
| Border        | L T R B        | Толщина рамка. По порядку - Лево, верх, право, низ        |
| BorderColor   | R G B A        | Цвет рамки                                                |
| BorderColor2  | R G B A        | Второстепенный цвет рамки                                 |
| Color         | r g b a        | Базовый цвет.                                             |
| Color2        | r g b a        | Второстепенный цвет.                                      |
| Color         | T              | Цвет команды. Так же поддерживается bgcolor и bordercolor |
| Color         | E              | Цвет вражеской команды. Так же поддерживается             |
| Direction     | L/R/T/B        | Направление: лево->право/право->лево/верх->низ/низ->верх. |
| Doublebar     |                | Двойная полоска здоровья/брони/патронов.                  |
| Fade          | r g b a        | Затухание к этому цвету.                                  |
| Fadedelay     | milliseconds   | Скорость затухания.                                       |
| Fill          |                | Заливка цветом BgColor.                                   |
| Font          | name или число | Название шрифта или индекс шрифта (0-18).                 |
| FontSize      | w h            | Размер шрифта ширина и высота.                            |
| Image         | string         | Путь к шейдеру или картинке.                              |
| Image2        | string         | Путь к шейдеру или картинке для второго слоя.             |
| imageAlignh   | L/C/R          | Выравнивание изображения по горизонтали.                  |
| imageAlignv   | T/C/B          | Выравнивание изображения по вертикали.                    |
| MaxChars      | n              | Ограничить текст n видимыми символами (цвет. коды не в счёт). |
| Monospace     |                | Использовать моноширинную печать.                         |
| Rect          | x y w h        | Координаты и размер элемента.                             |
| Text          | string         | Текстовая строка.                                         |
| textalign     | L/C/R          | Выравнивание текста лево/центр/право.                     |
| textstyle     | flags          | Флаги текста. 1 - без тени.                               |
| Time          | milliseconds   | Время отображения на экране.                              |
| Style         | flags          | Стиль элемента - цифра                                    |
| VisFlags      | string         | Изменить дефолтные настройки видимости                    |




## Пояснения к некоторым элементам

### Обрезка имён (MaxChars)

- Элементы `player_name`, `AttackerName`, `FollowMessage`, `FragMessage`, `Name_OWN`, `Name_NME`, `TargetName` обрезают текст по ширине `rect` в пикселях (как `Obituary`), если ширина больше 0. При ширине 0 текст не обрезается.
- `maxchars n` дополнительно ограничивает текст n видимыми символами; цветовые коды `^X` не считаются. Если заданы и ширина, и `maxchars`, срабатывает более строгое ограничение.
- У `FollowMessage` и `FragMessage` ограничение действует на всю строку целиком.
- Пример: `TargetName { rect 320 284 80 12; alignh C; maxchars 12; }`

### !DEFAULT

- Используется для установки дефолтовых значений команд для последующих элементов. Для отмены используйте пустой элемент: `!DEFAULT {}`

### exec / execute

- Выполняет консольные команды при загрузке конфига худа.
- Команды указываются внутри фигурных скобок, разделяются пробелами или переносами строк.
- Можно использовать несколько команд, разделяя их пробелами или точкой с запятой.

**Синтаксис:**
```
exec {
    cg_fov 100
    exec myconfig.cfg
}

execute { cg_fov 100; exec myconfig.cfg }
```

**Примечание:** Элемент выполняется только при загрузке конфига, не отрисовывается на экране.

### Chat1 - Chat16

- Сообщение появляется сначала в Сhat1 и по мере поступления новых сообщений сдвигается в следующие элементы.
- Rect (3 аргумент) - устанавливает масимальную ширину строчки

### TeamTask1 - TeamTask8

- Style 1 — белый очищенный ник отправителя (без ^-кодов в имени)

### color

- При color "E" или "T" - `color2` регулирует прозрачность (color2 0 0 0 1) где 1 - прозрачность. 

### Text

- `text "..."` — кастомная строка (PreDecorate/PostDecorate и другие элементы с `text`).
- `^cT` / `^cE` — цвет своей / вражеской команды (только для значения `text "..."`).
- Пример: `text "^cE ENEMY ^cT TEAM";`

### ItemPickup

- Style 2 - вывод времени подбора предмета (без названия предмета)
- Style 3 - вывод имени предмета (без времени)

### Font

Доступные шрифты:

- id
- idblock
- sansman
- cpma
- m1rage
- elite_emoji
- diablo
- eternal
- qlnumbers
- elite
- elitebigchars
- eliteeternal
- bigcharseliteeternal
- elitestoropia
- bigcharselitestoropia
- bigcharseliteorbitron
- eliteorbitron
- q4stroggnumbers
- q4marinenumbers

### WeaponList 

- Список оружия. Командой `Rect` указывается размер иконки одного оружия. Размер текстового поля определяется автоматически исходя из размера шрифта. 
- Для выбора типа списка (левый/правый/горизонтальный) используется команда `TextAlign`.
- Для изменения цвета выбранного оружия используйте `color2`

### StatusBar_HealthBar StatusBar_ArmorBar StatusBar_AmmoBar TargetStatusBar

- Doublebar - включить двойную полосу
- Direction - Направление полосы
- Image - Путь к изображению для полосы.
- Image2 - Путь к изображению для второго слоя полосы.
- AlignH / AlignV - выравнивание полоски по якорю `rect` (x/y).

Только для здоровья и брони: (StatusBar_HealthBar / StatusBar_ArmorBar)
- Style 1 - цвет зависит от хп, 
- Style 2 - обе полосы в одном месте, цвет задаётся через `color` и `color2`.
- Style 3 - то же что и Style 2, но при достижении значения установленного в cg_healthLow - бары красятся в красный цвет.

Только для патронов: (StatusBar_AmmoBar)
- color2 - изменить цвет среднего значение боезапаса (дефолт - оранжевый)
- weaponMaxValue - задать максимальное значение для определенных оружий. Формат: номер оружия значение номер оружия значение. По умолчанию для всех оружий 200. Пример: `weaponMaxValue 1 50 2 100` (оружие 1 - максимум 50, оружие 2 - максимум 100). У пилы (WP_GAUNTLET) нет патронов.

 Только для полоски здоровья при наведени: (TargetStatusBar)
- Style 1 - цвет зависит от HP/AP цели под прицелом.
- Style 2 - color и color2.
- Style 3 - то же что и Style 2, но при достижении значения установленного в cg_healthLow — цвет зависит от HP/AP цели (cg_healthColorLevels).

### StatusBar_HealthCount StatusBar_ArmorCount 

- Style 1 - цвет значений задаётся через `color` для > healthMid и `color2` для < healthMid
- Style 2 - Ограничивает вывод значением 999

### Score_Limit, Timelimit

- Команда `Text` задаёт свой текст, который выводится перед числовым значением (без `Text` — только число). Пример: `text "Limit: "` → `Limit: 20`

### VisFlags 

`visflags` дополняют дефолты элемента из таблицы (не заменяют их). Префикс `!` снимает соответствующий дефолт и включает обратное условие видимости.

Варианты: 
- im - видно в режиме intermission
- teamonly - видно в только в командных режимах
- spectator - видно в режиме спектатора
- dead - видно если игрок мертв
- killcam - видно при просмотре killcam. Включено по умолчанию у fragmessage, followmessage, gametime, targetname, name_own, name_nme, player_name, attackername, rewardicons, rewardnumbers; убрать - !killcam
- warmup - видно во время разминки (warmup)
- promode - видно при CPM-физике (OSDF CPM, OSP Promode, CPMA Promode)
- enterchat - видно когда открыт /enterchat
- showchat - видно когда открыт +showchat (история чата)
- printui - видно когда на экране есть активный PrintUI
- bestats - видно когда на экране отображается окно BEStats (+wstats / autoaction)
- demohide - скрывать в режиме просмотра демо
- scoreshide - скрывать в режиме просмотра счета
- key1show - скрывать если не нажата кнопка +shudkey1
- key2show - скрывать если не нажата кнопка +shudkey2
- key3show - скрывать если не нажата кнопка +shudkey3
- key4show - скрывать если не нажата кнопка +shudkey4
- key5show - скрывать если не нажата кнопка +shudkey5
- key6show - скрывать если не нажата кнопка +shudkey6
- key7show - скрывать если не нажата кнопка +shudkey7
- key8show - скрывать если не нажата кнопка +shudkey8
- showempty - показывать пустые значения `для  элементов: weapon/player stats, tempAcc, Score_NME, StatusBar_ArmorCount, StatusBar_ArmorIcon, thaw_freezing_bar`. Для `StatusBar_ArmorIcon` белый цвет = нет типа брони.
- gt_ffa - скрывать при режиме игры каждый сам за себя (Free for all)
- gt_tourney -  скрывать при турнирном режиме игры (дуэли)
- gt_tdm -  скрывать при командном режиме игры. Только team death match
- gt_ctf - скрывать при режиме игры "Захват флага"
- gt_freezetag - скрывать при режиме игры "Freezetag/Unfreeze"
- gt_clanarena - скрывать при режиме игры "Clan Arena"
- gauntlet - видно только когда активно оружие Gauntlet
- machinegun - видно только когда активно оружие Machinegun
- shotgun - видно только когда активно оружие Shotgun
- grenade - видно только когда активно оружие Grenade Launcher
- rocket - видно только когда активно оружие Rocket Launcher
- lightning - видно только когда активно оружие Lightning Gun
- railgun - видно только когда активно оружие Railgun
- plasma - видно только когда активно оружие Plasmagun
- bfg - видно только когда активно оружие BFG
- lowhp - показывать когда мало здоровья (cg_healthLow)
- style1 - style4 - видно только при совпадении с cg_shudStyle (1-4). Не занимают биты остальных флагов.

Можно указывать несколько вариантов через пробел:

    visflags teamonly key1show;
    visflags machinegun rocket lightning;

Любой флаг из списка выше можно записать с префиксом `!` — для него применяется обратное условие видимости.

### Obituary1 - Obituary8

- Styles - битмаска (по умолчанию 4+8 включено)
- Style 1 - цвет команды на фоне ника, при этом можно задать прозрачность фона через `BgColor`.
- Style 2 - ники игроков окрашены в цвет команды.
- Style 4 - цвет меняется только у союзников
- Style 8 - цвет меняется только у врагов
- Выделение событий клиента через bgcolor, первые 3 аргумента, т.е. RGB. Например `BgColor 0.3 0.3 0.3 0.3` Будет выделять ваши события прозрачным белым 
- Так же выделить события можно и рамкой, `border 1 1 1 1` и `borderColor 1 1 1 1`

## tempAcc_current

- Битовая маска для `Style`:
    1 - Дробное число с одним знакоп после запятой
    2 - Цвет числа определяется по границам 

- Границы для цветов <30, <50, <60, >60

## WeaponStats_## и CurrentWeaponStats

- Style 1 — Дробное число с одним знаком после запятой

## PlayerStats_damage_ratio

- Битовая маска для `Style`
    1 - Выводит процент вместо коэфициента (Коэфициент * 100)
    2 - Цвет числа определяется по границам 

## StatusBar_AmmoCount  

- Цвет затенения значения при перезарядке можно установить через color2
- Отключить затенение через style (любое значение), или установить для color2 значение равное color 

## Grid

- Rect {x y w h} - Смещение сетки по x и y (начальная точка), w и h - размер ячейки (ширина и высота).
- Советую использовать смещение -0.5 -0.5
- Color - основной цвет линий сетки.
- Color2 (опционально) - второстепенный цвет. Если задан, линии сетки будут чередоваться между основным цветом (Color) и второстепенным (Color2).
- Style 1 - выводит подписи только вдоль верхнего и левого края сетки.
  - Текст считывается автоматически из шага сетки: по горизонтали — rect.w, по вертикали — rect.h.
  - Размер шрифта принудительно вычисляется как rect.w / 4 и rect.h / 2.5.
  - Выбор шрифта осуществляется через `font`.
  - `text` игнорируется для этого режима.

## localtime

- Style 1 - 12-часовой формат времени

## localdate

- Style 1 - ММ.ДД.ГГГГ (MM.DD.YYYY)

## recordingdemo

- Style 1 - мигающий режим (элемент периодически скрывается/показывается).
- Можно задать своё изображение через `image "image/shader path"`.
- Можно задать текст через `text "text"`.

## FlagStatus_OWN / FlagStatus_NME / FlagStatus_CARRY

- `FlagStatus_OWN` / `FlagStatus_NME` — статус флага своей и вражеской команды (на базе, у игрока, брошен); вид иконки зависит от состояния.
- `FlagStatus_CARRY` — только пока вы несёте флаг; всегда одна и та же картинка (без состояний база/брошен). Какой флаг несёте (красный, синий, нейтральный), определяется автоматически.
- Для `FlagStatus_CARRY` можно задать свою иконку: `image "icons/your_icon.tga"` (или путь к shader). Без `image` используется стандартная иконка флага. Цвет — `color`, размер и выравнивание — `rect`, `imageAlignh`, `imageAlignv`.

## FPS

- Style 1 - число FPS без суффикса "fps"

## spectators

- style 2 - убрать надпись "Spectators:"
- `rect h` — максимум строк с никами (0 = без лимита). Заголовок не считается.

## Spectator_ItemSpawns / Spectator_ItemSpawnsRed / Spectator_ItemSpawnsBlue

- Таймеры респавна предметов для зрителя.
- `Spectator_ItemSpawns` — все стороны; `Red` / `Blue` — фильтр по стороне.
- По умолчанию вертикально: `rect w` — ширина, `rect h` — отступ между ячейками (`0` = 2).
- Вертикально: `alignh L`/`R` — иконка слева/справа (без alignh: у Blue справа, иначе слева).
- `alignh C` — горизонтально: `rect x` — центр блока, `rect w` — отступ, `rect h` — высота ячейки.
- `alignv T`/`C` — иконка сверху, значение снизу; `alignv B` — наоборот.

## Spectator_ItemPickups1 - Spectator_ItemPickups8

- Лента подборов предметов для зрителя. Сообщение появляется сначала в `Spectator_ItemPickups1` и сдвигается в следующие элементы.

## team1-16 (team overlay)
- Style 1 - компактный режим, выводится только ник и здоровье
- Style 2 - QL-like. `color` — HP, `color2` — AP.
- rect x y w h - аргумент w задаёт ширину области ника (style 0/1) или блока ника/полос (style 2); h — высота строки (у style 2 ещё размер квадрата)

## teamRed1-8 / teamBlue1-8
- Как team1-8, но показывают красную и синюю команды отдельно — только когда вы в спектаторах.
- Нужны team-режим, `cg_drawTeamOverlay` и сервер OSP2-BE.
- Параметры (style, rect и т.д.) — как у team1-8.

## roundwarmup_fight roundwarmup_text
- Есть возможность задать свой текст через { text "Your text"; }

## roundwarmup_time
- Style 1 - вывод времени без 'sec'
- Style 2 - цвет времени изменяется по мере приближения к 0

## laststanding
- Текст по умолчанию: `The Last Standing`. Свой текст/картинка — `text` / `image` (как у roundwarmup_*).
- `time` — длительность показа в мс; без `time` — пока условие активно.
- `style 1` — звук `sound/feedback/laststanding.wav` при появлении.

## thaw_own / thaw_freezing
- Только на OSP2-BE серверах.
- `text` / `image` — как у laststanding.
- `style 1` (`thaw_own`) — только разморозка союзником (скрыть авто).

## thaw_own_bar / thaw_freezing_bar
- Только на OSP2-BE серверах. Параметры — как у StatusBar_*Bar.
- `style 1` — только ally-thaw (own); `2` — doublebar overlay; `3` — оба.
- `visflags showempty` — пустой bar при 0% (для `thaw_freezing_bar`).

## respawnmessage
- Только на OSP2-BE. Не показывается в freeze. По умолчанию `visflags dead`.
- Пока мёртв: таймер до респауна атакой и до принудительного (`Respawn in A (B)` и короткие варианты).

## centermessage
- Rect (3 аргумент) — сколько символов в строке до переноса; при `0` — 40.
