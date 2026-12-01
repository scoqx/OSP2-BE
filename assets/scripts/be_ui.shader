// New menu (be_ui) icons: white with alpha, tinted by the code (rgbGen vertex).
// Mipmapped: the 512x512 pictures are drawn at 10-20 pixels.

gfx/be_ui/star
{
	nopicmip
	{
		map gfx/be_ui/star.tga
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}

gfx/be_ui/star_solid
{
	nopicmip
	{
		map gfx/be_ui/star_solid.tga
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}

// 32x32, thin lines: drawn at about its own size (14 units = 32 px at 1080p), no mipmaps
gfx/be_ui/reload
{
	nopicmip
	nomipmaps
	{
		map gfx/be_ui/reload.tga
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}

// thin outline of the reload button (64x64, 2.5 px line), drawn at about 34 px
gfx/be_ui/reload_ring
{
	nopicmip
	nomipmaps
	{
		clampMap gfx/be_ui/reload_ring.tga
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}

// Player preview room: floor and wall (dark versions of the pak0 gothic
// largerblock3b3dim / streetbricks14, shipped in the mod pk3).
// Opaque, so the shadow mark (a polygonOffset decal)
// draws over the floor; the code shades them per vertex.
gfx/be_ui/platform
{
	nopicmip
	{
		map gfx/be_ui/preview_floor.jpg
		rgbGen vertex
	}
}

gfx/be_ui/wall
{
	nopicmip
	{
		map gfx/be_ui/preview_wall.jpg
		rgbGen vertex
	}
}

// color strip of color rows: black, white, hue circle (tools/gen_ui_kit.py)
gfx/be_ui/hue
{
	nopicmip
	nomipmaps
	{
		clampMap gfx/be_ui/hue.tga
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}

// New menu backgrounds. A player can override any of them with a shader of the
// same name in their own pk3 (any stages: tcMod, animMap, several layers...).
//   gfx/be_ui/menuback       - main menu
//   gfx/be_ui/menubacknologo - other menu pages with ui_menuBgStyle 0; black by default
//   gfx/be_ui/loadback       - the same background fading out over the game;
//                              its stages need "blendfunc blend" + "alphaGen vertex"
//   gfx/be_ui/loadoverlay    - second layer over the background on the connect and
//                              map loading screens (not while fading); empty by default
gfx/be_ui/loadoverlay
{
	nopicmip
	nomipmaps
	{
		map $whiteimage
		blendfunc GL_ZERO GL_ONE
	}
}

gfx/be_ui/menuback
{
	nopicmip
	nomipmaps
	{
		map gfx/be_ui/menuback.jpg
	}
}

gfx/be_ui/menubacknologo
{
	nopicmip
	nomipmaps
	{
		map $whiteimage
		rgbGen const ( 0 0 0 )
	}
}

gfx/be_ui/loadback
{
	nopicmip
	nomipmaps
	{
		clampMap gfx/be_ui/menuback.jpg
		blendfunc blend
		rgbGen vertex
		alphaGen vertex
	}
}
