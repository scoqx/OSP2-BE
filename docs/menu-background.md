# Свой фон нового меню

Фон нового меню (`be_newMenu 1`) — это шейдеры из `scripts/be_ui.shader`. Чтобы поставить свой фон, объяви в своём pk3 шейдер с тем же именем. Твой pk3 должен грузиться после pk3 OSP2-BE: имя по алфавиту после `zz-osp-pak*`, например `zzz-mymenu.pk3`.

| Шейдер | Где виден |
|---|---|
| `gfx/be_ui/menuback` | главное меню, экран подключения, загрузка карты |
| `gfx/be_ui/menubacknologo` | остальные страницы меню (при `ui_menuBgStyle 1`) |
| `gfx/be_ui/loadback` | тот же фон, когда он плавно исчезает поверх игры |
| `gfx/be_ui/loadoverlay` | второй слой поверх фона на экранах подключения и загрузки карты (по умолчанию пустой; при затухании не рисуется) |

`be_infoDetail` по-прежнему добавляет поверх ещё и детальную текстуру `levelShotDetail`.

У `gfx/be_ui/loadback` все стадии должны быть с `blendfunc blend` и `alphaGen vertex`, иначе фон не исчезнет плавно.

Пример:

```
gfx/be_ui/menuback
{
	nopicmip
	nomipmaps
	{
		map textures/mymenu/back.jpg
	}
	{
		map textures/mymenu/clouds.tga
		blendfunc add
		tcMod scroll 0.02 0
	}
}

gfx/be_ui/loadback
{
	nopicmip
	nomipmaps
	{
		clampMap textures/mymenu/back.jpg
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}
```
