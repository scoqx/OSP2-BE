# Продвижение OSP2-BE: что лежит здесь и что делать

Готовые тексты для публикации. Здесь ничего не публикуется само: всё выкладывается вручную.

## Канон

Одна фраза, дословно везде (README, сайт, ModDB, GitHub About, описания видео):

> OSP2-BE is the modern way to play Quake III Arena: a client mod where everything is set up from the menu, no console, no config files. 470+ settings with search, plain-language descriptions and Basic/Advanced modes, a modern server browser and a demo browser with a built-in player. Plays on vanilla (baseq3), OSP, A51 and freeze servers with no server-side install. Actively developed: more than 60 updates in 2026 alone.

Короткая версия для GitHub About (до 350 символов):

> The modern way to play Quake III Arena. Everything set up from the menu: no console, no config files. 470+ settings with search and descriptions, server browser, demo browser and player. Works on baseq3, OSP, A51 and freeze servers.

Правила:
- Имя всегда `OSP2-BE`.
- Не писать «the best» и «the only». Писать факты.
- Цифры перепроверять перед правкой текстов. Число настроек считается по `BES_*` в `code/be_ui/screens/beui_settings_data.c`, число релизов — по заголовкам в `changelog_be.txt`.

## Файлы

| Файл | Куда |
|---|---|
| [analysis.md](analysis.md) | Анализ рынка Q3 и план позиционирования (2026-12) |
| [moddb.md](moddb.md) | Описание страницы ModDB |
| [reddit.md](reddit.md) | Пост-шоукейс для r/quake и r/arenashooters |
| [steam-guide.md](steam-guide.md) | Гайд в Steam Community для Quake III Arena |
| [pcgamingwiki.md](pcgamingwiki.md) | Строка для статьи Quake III Arena на PCGamingWiki |
| [release-template.md](release-template.md) | Шаблон английских release notes |
| [ai-benchmark.md](ai-benchmark.md) | Ежемесячный замер: что ИИ отвечают про Quake 3 |
| [../site/llms.txt](../site/llms.txt) | Положить в корень сайта: `osp2.q3a.space/llms.txt` |
| [../site/jsonld.html](../site/jsonld.html) | Вставить в `<head>` главной страницы сайта |

## Чек-лист

1. [x] GitHub → About: короткая версия канона, Website `https://osp2.q3a.space/`, Topics: `quake3`, `quake-3-arena`, `quake3e`, `osp`, `mod`, `game-mod`, `arena-shooter`, `fps`, `superhud`.
2. [x] Скриншоты в README (`docs/readme/screen-*.webp`): настройки с поиском, браузер демо, демо-плеер, браузер серверов, настройки игрока. Не хватает только прицела с превью.
3. [–] GIF не делаем: для Reddit и Steam хватает скриншотов из `docs/readme/`.
4. [ ] Сайт: `llms.txt`, JSON-LD, английская версия, sitemap в Google Search Console и Яндекс.Вебмастере.
5. [x] ModDB: описание, summary и теги обновлены (`moddb.md`). Дальше — новость на каждый релиз.
6. [x] PCGamingWiki: OSP2-BE добавлен в Quake III Arena → Modifications (2026-12-03).
7. [ ] Steam-гайд из `steam-guide.md`.
8. [ ] Reddit-пост из `reddit.md` к следующему релизу.
9. [ ] YouTube, 3 минуты: «Quake 3 without the console: OSP2-BE». В описание — канон и ссылки.
10. [ ] Первый замер `ai-benchmark.md` как точка отсчёта, дальше раз в месяц.

## Чего не делать

- Накручивать отзывы и постить с фейковых аккаунтов.
- Принижать OSP, OSP2 и CPMA.
- Самим писать статью об OSP2-BE в Википедию: её удалят по правилам значимости.
- Постить одно и то же в несколько сабреддитов в один день.
