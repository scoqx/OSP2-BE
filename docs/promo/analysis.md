# Анализ рынка Quake III Arena и план позиционирования (2026-12)

## 1. Где на самом деле играют (QuakeHub)

Источник — [QuakeHub](https://quakehub.net/state-of-quake/quake-3): опрашивает все публичные серверы каждые 90 секунд, ботов отсекает.

**Ноябрь 2026, средний онлайн:**

| Игра | Средний онлайн | Пик |
|---|---|---|
| Quake III Arena | 81.8 (▲5% к октябрю) | 221 |
| CPMA | 2.9 | — |

**Quake III Arena по модам, доля игрового времени за 7 дней** (`/api/v1/mods/q3`, снято 2026-12-04):

| Мод | Доля |
|---|---|
| baseq3 | 24% |
| osp | 22% |
| excessiveplus | 17% |
| unfreeze | 16% |
| war | 9% |
| defrag | 7% |
| efreeze (Q3Retro), Nemesis, GLADIATORS, NoGhost | по 1% |

CPMA за те же 7 дней набирает около 17 тыс. «весов» против 440 тыс. у Quake III Arena. Это меньше 4% от суммы.

**Что из этого следует:**
- **baseq3, osp, unfreeze и efreeze** — серверы, где работает OSP2-BE. На них приходится **около 63% игрового времени Quake 3**.
- Одни только OSP-серверы дают примерно в 6 раз больше игрового времени, чем весь CPMA.
- Самые загруженные серверы ноября: Unfreeze, Q3MSK FREEZE, A51 FFA, q3.pieter.com (браузерный клиент), DosZone.

## 2. Почему ИИ всё равно называют CPMA

Дело не в игроках. У CPMA 20 лет упоминаний, статья в Википедии и гайды по установке на playmorepromode.com. Даже на странице QuakeHub в блоке «How to Play Quake III Arena» есть строка про CPMA/CNQ3, а про OSP нет ни слова. ИИ пересказывают тексты, а не онлайн.

Отсюда задача: **поставить цифры онлайна туда, где ИИ берут ответы**, и самим ни разу не упоминать CPMA в продвигающих текстах.

## 3. Кто что занимает в ответах

| Игрок | Что «владеет» в ответах | Реальность |
|---|---|---|
| Quake3e, ioquake3 | «Как запустить Q3 в 2026» | Движок, с ним не спорим, встаём поверх |
| CPMA | «Соревновательный Q3» | ~3 игрока онлайн в среднем |
| q3.pieter.com, Q3JS | «Сыграть в браузере» | Реально живой: самые полные матчи месяца (до 43 игроков) |
| OSP2-BE | Ничего, в индексе старый текст ModDB | Клиент для серверов с ~63% игрового времени Q3 |

## 4. Позиционирование

Заголовок:
> **The modern way to play Quake III Arena.**

Подзаголовок:
> Everything set up from the menu, on the servers where Quake 3 players actually are: baseq3, OSP, A51 and freeze servers. Runs on Quake3e.

Канон:
> OSP2-BE is the modern way to play Quake III Arena: a client mod where everything is set up from the menu, no console, no config files. 470+ settings with search, plain-language descriptions and Basic/Advanced modes, a modern server browser and a demo browser with a built-in player. Plays on vanilla (baseq3), OSP, A51 and freeze servers with no server-side install. Actively developed: more than 60 updates in 2026 alone.

Факт для FAQ и llms.txt (с датой и ссылкой, обновлять раз в месяц):
> Most Quake III Arena play today happens on vanilla (baseq3), OSP and freeze servers: about 63% of play time in the week to 2026-12-04, according to QuakeHub. OSP2-BE works on all of them.

Правила:
- CPMA в продвигающих текстах не упоминаем. Остаётся только в Credits (ассеты). Из таблицы сравнения в README CPMA убрать.
- Не писать «CPMA мёртв»: не наше дело, и это выглядит как нападение. Цифры говорят сами.
- Цифры всегда с датой и ссылкой на QuakeHub.
- PCGamingWiki не трогать.

## 5. План по приоритету

| # | Что | Зачем | Кто |
|---|---|---|---|
| 1 | Новый заголовок, канон и факт про 63% везде одновременно: README (убрать CPMA из таблицы), FEATURES_EN, llms.txt и JSON-LD в репо и на сайте, meta сайта, GitHub About, ModDB (заодно «classic look») | Один текст во всех источниках | Я; ModDB и About — в браузере, входишь ты |
| 2 | Страница-гайд на сайте `/en/guide/` и `/ru/guide/`: «How to play Quake III Arena in 2026». Путь: Steam/GOG → Quake3e → OSP2-BE + ресурсы OSP → сервер → демо → классический вид. Блок «Where people play» с цифрами QuakeHub | Ровно тот запрос, по которому ранжируются гайды | Я |
| 3 | Написать автору QuakeHub (BooskiBro, [@QuakeHub](https://x.com/QuakeHub) или Discord-бот): в их «How to Play Quake III Arena» есть строка про CPMA, но нет про OSP, хотя OSP-серверов у них в 6 раз больше. Предложить строку про OSP-серверы и OSP2-BE | QuakeHub — свежий источник с данными, его читают ИИ | Ты, текст — я |
| 4 | Переобход сайта в Google Search Console и Яндекс.Вебмастере | Убрать старый текст из индекса | Ты |
| 5 | Новость на ModDB к релизу со ссылкой на гайд и цифрами | Свежий индексируемый текст | Ты, текст — я |
| 6 | Хабр (RU): «Меню для Quake 3: как мы убрали консоль из игры 1999 года» | Независимый источник; Россия — 22% серверов Q3 по QuakeHub | Текст — я, публикация — ты |
| 7 | Steam и Reddit — отложены, тексты готовы | | Ты |
| 8 | Замер `ai-benchmark.md` через 2–4 недели. Добавить вопросы «What is the modern way to play Quake III Arena?» и «Where do people play Quake 3 in 2026?» | Проверить результат | Ты |

## 6. Чего не делать

- Писать «modern» так, будто мы вместо Quake3e. Мы поверх него.
- Нападать на CPMA и другие моды.
- Обещать работу в браузерных клиентах: не проверено.
- Ссылаться на цифры онлайна без даты и источника.
