gfx/misc/hbox
{
	nopicmip

	{
		map gfx/misc/hbox.tga
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}

gfx/misc/hbox_nocull
{
	nopicmip
	cull none

	{
		map gfx/misc/hbox.tga
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}

sprites/frozenFoeTag
{
  nomipmaps
  nopicmip
  {
    map sprites/frozenFoeTag2.tga
    blendFunc blend
    rgbgen vertex
  }
}

sprites/foe
{
	nomipmaps
	nopicmip
	{
	map sprites/foe2.tga
    blendFunc GL_ONE GL_ONE
    rgbgen entity
	}
}

sprites/foeNew2
{
	nomipmaps
	nopicmip
	{
	map sprites/foeNew.tga
    blendfunc blend
    rgbgen entity
	}
}

textures/effects/frozen
{
  deformvertexes wave 100 sin 3 0 0 0
  {
    map textures/effects/frozen.tga
    blendFunc GL_ONE GL_ONE
		tcGen environment
    tcmod rotate 30
    tcmod scroll 1 .1
    rgbGen entity
  }
}

textures/effects/frozenNew
{
  deformvertexes wave 100 sin 1.15 0 0 0
  {
    map textures/effects/frozen2.tga
    blendFunc GL_SRC_ALPHA GL_ONE
	tcGen environment
    tcmod rotate 30
    tcmod scroll 0.4 .1
    rgbGen entity
  }
}

// Honey Bunny QT's wet melting ice 
textures/effects/frozenNew2
{
    // inflate the model by 1.15 units
    deformvertexes wave 100 sin 1.15 0 0 0
    
    // physics and rendering rules
    surfaceparm trans
    surfaceparm nolightmap
    surfaceparm slick      

    // the milky inner frost
    {
        map textures/effects/milky-ice.tga
        blendFunc blend
        tcMod turb 0 0.05 0 0.1
        rgbGen entity
    }

    // the ice scratches
    {
        map textures/effects/scratches.tga
        tcMod scroll 0.001  0.003
        blendFunc add 
    }

    // the hard glass reflection (ambient)
    {
        map textures/effects/tinfx2c.tga
        tcGen environment 
        blendFunc add
        rgbGen wave sin 0.5 0 0 0
    }

    // the "wet jesus" hack (dynamic specular if this even works)
    {
        map textures/effects/drops.tga
        blendFunc GL_SRC_ALPHA GL_ONE
        alphaGen lightingSpecular
        tcMod scroll 0 -0.05
        rgbGen entity
    }
}

damageIndicator2
{
	sort nearest
	nopicmip
	{
		clampmap gfx/2d/damage_indicator2.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

//first person  Gun (cg_drawgun 3 shader)

firstPersonGun 
{
	sort nearest
    {
        map gfx/2d/white64.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        rgbGen entity
		alphaGen entity
    }
}

// fullbright shaders
// for player model
fBright
{
	{
		map $whiteimage
		blendFunc GL_ONE GL_ZERO
		rgbGen entity
	}
	{
		map $whiteimage
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identityLighting
	}
}

fBrightVertexLight
{
	{
		map $whiteimage
		blendFunc GL_ONE GL_ZERO
		rgbGen entity
	}
}

// for weapons and items
fBrightItems
{
	{
		map $whiteimage
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen entity
		alphaGen entity
	}
}

specXrayOccluded
{
	nopicmip
	{
		map $whiteimage
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen entity
		alphaGen entity
	}
}

// obituaries
ObituariesSkull {
	nopicmip
    {
        map icons/obituaries/ObituariesSkull.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesFallenCrashed {
	nopicmip
    {
        map icons/obituaries/fallencrashed.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesFalling {
	nopicmip
    {
        map icons/obituaries/falling.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesDrowned {
	nopicmip
    {
        map icons/obituaries/drowned.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity	
		alphaGen vertex
    }
}

ObituariesLava {
	nopicmip
    {
        map icons/obituaries/lava.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesTelefrag {
	nopicmip
    {
        map icons/obituaries/telefrag.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesMelted {
	nopicmip
    {
        map icons/obituaries/melted.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesRocketDirect {
	nopicmip
    {
        map icons/iconw_rocket.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
    {
        map icons/obituaries/targetHit.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesGrenadeDirect {
	nopicmip
    {
        map icons/iconw_grenade.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
    {
        map icons/obituaries/targetHit.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesPlasmaDirect {
	nopicmip
    {
        map icons/iconw_plasma.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
    {
        map icons/obituaries/targetHit.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesBFGDirect {
	nopicmip
    {
        map icons/iconw_BFG.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
    {
        map icons/obituaries/targetHit.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
        rgbGen identity
		alphaGen vertex
    }
}

ObituariesDroppedEnvirosuit
{
	nopicmip
	{
		map icons/envirosuit.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen	vertex
	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedQuad
{
	nopicmip
	{
		map icons/quad.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex

	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedHaste
{
	nopicmip
	{
		map icons/haste.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex
	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedInvis
{
	nopicmip
	{
		map icons/invis.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex
	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedRegen
{
	nopicmip
	{
		map icons/regen.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex
	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedFlight
{
	nopicmip
	{
		map icons/flight.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex
	}
    {
       map icons/obituaries/droppedPu.tga
       blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
       rgbGen identity
       alphaGen vertex
    }
}

ObituariesDroppedFlag
{
	nomipmaps
	nopicmip
	{
		map sprites/teamTasks/flag.tga
		blendfunc blend
		rgbgen vertex
	}
	{
		map icons/obituaries/droppedPu.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		alphaGen vertex
	}
}

hboxNew
{
	nopicmip
	{
		map *white
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}

hboxNew_nocull
{
	nopicmip
	cull none
	{
		map *white
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}

hboxNew_cullback
{
	nopicmip
	cull back
	{
		map *white
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}

outlineMedium
{
	nopicmip
  	nomipmaps
    deformVertexes wave 1 sin 1.1 0 0 0
	cull back
	{
		map *white
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen entity	
	}
}   

outlineThin
{
	nopicmip
  	nomipmaps
    deformVertexes wave 1000 sin 0.45 0 1000 1
	cull back
	{
		map *white
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen entity	
	}
}

// cg_altPlasma
// 2 (BE)
plasmaExplosion_old
{
	nopicmip
  	nomipmaps
	cull disable
	{
		clampmap models/weaphits/plasmaboom_old.tga
		blendfunc add
                tcMod stretch triangle .6 0.1 0 8
                tcmod rotate 999
                rgbGen wave inversesawtooth 0 1 0 1.5
	}
}

sprites/plasma_old
{
	nopicmip
  	nomipmaps
	cull disable
	{
		clampmap sprites/plasma_old.tga
		blendfunc GL_ONE GL_ONE
                tcMod rotate 931
	}
}

gfx/damage/plasma_mrk_be
{
	nopicmip
  	nomipmaps
	polygonOffset
	{
		map gfx/damage/plasma_mrk_be.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

// 3 (QL-like)
sprites/plasmaQL
{
	nopicmip
  	nomipmaps
	cull disable
	{
		clampmap sprites/plasmaQL.jpg
		blendfunc add
                tcMod rotate 931
	}
}

plasmaExplosionQL
{
	nopicmip
	cull disable
	{
		clampmap models/weaphits/plasmaboom_ql.jpg
		blendfunc add
                tcMod stretch triangle .6 0.1 0 8
                tcmod rotate 999
                rgbGen wave inversesawtooth 0 1 0 1.5
	}
}

// new blood (cg_oldBlood 0), cg_damageDraw 1 screen splat
beBloodScreen
{
	sort nearest
	nopicmip
	nomipmaps
	{
		clampmap gfx/damage/be_blood_screen.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

// hit spurt — new bloodExplosion (tint/alpha from code)
beBloodExplosion
{
	cull disable
	nopicmip
	{
		animmap 5 models/weaphits/be_blood201.tga models/weaphits/be_blood202.tga models/weaphits/be_blood203.tga models/weaphits/be_blood204.tga models/weaphits/be_blood205.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

beBloodExplosionNoPicMip
{
	cull disable
	nopicmip
	nomipmaps
	{
		animmap 5 models/weaphits/be_blood201.tga models/weaphits/be_blood202.tga models/weaphits/be_blood203.tga models/weaphits/be_blood204.tga models/weaphits/be_blood205.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

// wall marks — new bloodMark
beBloodMark
{
	nopicmip
	polygonOffset
	{
		clampmap gfx/damage/be_blood_stain.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

// gib trail — new bloodTrail (random 1 of 2 in code)
beBloodTrail
{
	nopicmip
	entityMergable
	{
		clampmap gfx/damage/be_blood_sprut_1.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

beBloodTrail2
{
	nopicmip
	entityMergable
	{
		clampmap gfx/damage/be_blood_sprut_2.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

// cg_altBlood
bloodExplosionNew
{
	nopicmip
  	nomipmaps
	{
		map gfx/damage/altBlood.jpg
		blendfunc add
		rgbGen entity
	}
}

gfx/2d/arrow_down
{
    {
       map gfx/2d/arrow.tga
       blendFunc blend
       rgbGen vertex
    }
}

gfx/2d/arrow_up
{
    {
       map gfx/2d/arrow.tga
       blendFunc blend
	   tcMod transform -1 0 0 -1 1 1
       rgbGen vertex
    }
}

markShadowNew
{
	nopicmip
  	nomipmaps
	polygonOffset
	{
		map gfx/damage/altShadow.tga
		blendfunc add
		rgbGen vertex
	}	
}

markShadowNew2
{
	nopicmip
  	nomipmaps
	polygonOffset
	{
		clampmap gfx/damage/altShadow2.tga
		blendfunc add
		rgbGen vertex
		tcmod rotate 50
	}	
}

markShadowNew3
{
	nopicmip
  	nomipmaps
	polygonOffset
	{
		map gfx/damage/shadow_fx02.tga
		blendfunc add
		rgbGen vertex
	}	
}

// temporal accuracy
tempAcc_LG_Icon 
{
    {
        map icons/interim.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        rgbGen identity
    }
    {
        map icons/iconw_lightning.tga
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        rgbGen identity
    }
}

disconnectedNew
{
	nopicmip
	{
		map gfx/2d/net.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
        depthWrite
		rgbGen vertex
	}
}

grenadeCPMANew
{
	nopicmip
    cull none
    {
        map models/ammo/grenadecpmanew_inv.tga
        rgbGen entity
        alphaGen entity
        blendFunc GL_ONE GL_ZERO
    }

    {
        map models/ammo/grenadecpmanew.tga
        rgbGen identity
        alphaGen vertex
        blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
    }
}

snowflake
{
	sort	underwater
	cull none
	entityMergable
	{
		map sprites/frozenFoeTag2.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen		vertex
		alphaGen	vertex
	}
}

// the dynamic light of the game on a flake (CG_AddSnow): added on top of it.
// Same sort as snowflake and drawn after it, so it is registered right after "snowflake"
snowflakeLit
{
	sort	underwater
	cull none
	entityMergable
	{
		map sprites/frozenFoeTag2.tga
		blendFunc GL_SRC_ALPHA GL_ONE
		rgbGen		vertex
		alphaGen	vertex
	}
}

altFullBrightShader
{
	sort nearest
    {
        map textures/effects/envmapghost.jpg
        blendfunc GL_SRC_ALPHA GL_ONE
	    tcmod rotate 30
        tcmod scroll 1 .1
        rgbGen entity
	    alphaGen entity
    }
}

// cg_shadowItems only (same look as altFullBrightShader / flag2Fullbright2, separate names)
beShadowItem
{
	sort nearest
	{
		map textures/effects/envmapghost.jpg
		blendfunc GL_SRC_ALPHA GL_ONE
		tcmod rotate 30
		tcmod scroll 1 .1
		rgbGen entity
		alphaGen entity
	}
}

beShadowItemFlag
{
	cull none
	sort nearest
	{
		map textures/effects/envmapghost.jpg
		blendfunc GL_SRC_ALPHA GL_ONE
		tcmod rotate 30
		tcmod scroll 1 .1
		rgbGen entity
		alphaGen entity
	}
}

bePassPlayer
{
	sort nearest
	{
		map textures/effects/envmapghost.jpg
		blendfunc GL_SRC_ALPHA GL_ONE
		tcmod rotate 30
		tcmod scroll 1 .1
		rgbGen entity
		alphaGen entity
	}
}

models/weapons2/grapple2/ball
{
	//novlcollapse
	nopicmip
	{
		map models/weapons2/grapple2/ball.jpg
		blendFunc GL_ONE GL_ZERO
		tcGen environment
		rgbGen lightingDiffuse
	}
}

models/weapons2/grapple2/spikes
{
	//novlcollapse
	nopicmip
	{
		map models/weapons2/grapple2/spikes.jpg
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		tcGen environment
		rgbGen lightingDiffuse
	}
}

grappleRope
{
	//novlcollapse
	nopicmip
	cull none
	{
		map models/weapons2/grapple2/grapplerope.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
}

weapons/fragEffect
{
  nopicmip  
    {
    map models/weapons2/fragEffect.tga
    blendFunc GL_ONE GL_ONE
    tcmod scroll -1.5 0
    rgbGen entity
  }
}


// From nemesis for cg_altPlasma 0/1/3
sprites/plasma_color
{
	cull disable
	{
		clampmap sprites/plasma_color.tga
		blendfunc GL_ONE GL_ONE
                tcMod rotate 931
			rgbgen entity
	}
    	{
		clampmap sprites/plasma_color2.tga
		blendfunc GL_ONE GL_ONE
                tcMod rotate 931
	}
}

// cg_smokeNew 1. Created/edited by diwoc for Black edition, 2024
smokePuffNew
{
	nopicmip
	nomipmaps
	cull none
	entityMergable
	{
		map gfx/misc/smokepuff3_new.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen		vertex
		alphaGen	vertex
	}
}

frozenGibTrail
{
	nopicmip
	nomipmaps
	cull none
	entityMergable
	{
		map gfx/misc/frozen_gib_trail.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

hasteSmokePuffNew
{
	nopicmip
	nomipmaps
	cull none
	entityMergable
	{
		map gfx/misc/smokepuff3_new.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen		vertex
		alphaGen	vertex
	}
}

// Muzzle flashes that can be colored: _color takes the entity color, _color2 stays white
models/weapons2/gauntlet/gauntlet3_color
{
	cull disable
	sort additive
	{
		animMap 10 models/weapons2/gauntlet/gauntlet3_color.jpg models/weapons2/gauntlet/gauntlet4_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		animMap 10 models/weapons2/gauntlet/gauntlet3_color2.jpg models/weapons2/gauntlet/gauntlet4_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/machinegun/f_machinegun_color
{
	sort additive
	cull disable
	{
		map models/weapons2/machinegun/f_machinegun_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/machinegun/f_machinegun_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/shotgun/f_shotgun_color
{
	sort additive
	cull disable
	{
		map models/weapons2/shotgun/f_shotgun_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/shotgun/f_shotgun_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/grenadel/f_grenadel_color
{
	sort additive
	cull disable
	{
		map models/weapons2/grenadel/f_grenadel_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/grenadel/f_grenadel_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/rocketl/f_rocketl_color
{
	sort additive
	cull disable
	{
		map models/weapons2/rocketl/f_rocketl_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/rocketl/f_rocketl_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/lightning/f_lightning_color
{
	sort additive
	cull disable
	{
		map models/weapons2/lightning/f_lightning_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/lightning/f_lightning_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/plasma/f_plasma_color
{
	sort additive
	cull disable
	{
		map models/weapons2/plasma/f_plasma_color.jpg
		blendfunc GL_ONE GL_ONE
		rgbgen entity
	}
	{
		map models/weapons2/plasma/f_plasma_color2.jpg
		blendfunc GL_ONE GL_ONE
	}
}

models/weapons2/bfg/f_bfg_color
{
	sort additive
	cull disable
	{
		clampmap models/weapons2/bfg/f_bfg_color.jpg
		blendfunc GL_ONE GL_ONE
		tcmod rotate 360
		rgbgen entity
	}
	{
		clampmap models/weapons2/bfg/f_bfg_color2.jpg
		blendfunc GL_ONE GL_ONE
		tcmod rotate 360
	}
	{
		clampmap models/weapons2/bfg/f_bfg2_color.jpg
		blendfunc GL_ONE GL_ONE
		tcmod rotate -129
		rgbgen entity
	}
	{
		clampmap models/weapons2/bfg/f_bfg2_color2.jpg
		blendfunc GL_ONE GL_ONE
		tcmod rotate -129
	}
}

// cg_drawSpawns 2 — client-only spawn markers (color via entity, no weapon plasma shader)
sprites/spawn_mark_plasma
{
	cull disable
	{
		clampmap sprites/spawn_mark_plasma.jpg
		blendfunc GL_ONE GL_ONE
		tcMod rotate 931
		rgbgen entity
	}
	{
		clampmap sprites/spawn_mark_plasma2.jpg
		blendfunc GL_ONE GL_ONE
		tcMod rotate 931
		rgbgen entity
	}
}

plasmaExplosion2
{
	cull disable
	{
		clampmap models/weaphits/plasmaboom_color.tga
		blendfunc add
                tcMod stretch triangle .6 0.1 0 8
                tcmod rotate 999
                rgbGen wave inversesawtooth 0 1 0 1.5
                rgbGen entity
	}
}

// For cg_altPlasma 2
sprites/plasma_color_old
{
	cull disable
	{
		clampmap sprites/plasma_old_color.tga
		blendfunc GL_ONE GL_ONE
                tcMod rotate 931
			rgbgen entity
	}
    {
		clampmap sprites/plasma_old_color2.tga
		blendfunc GL_ONE GL_ONE
                tcMod rotate 931
	}
}

plasmaExplosion2_old
{
	cull disable
	{
		clampmap models/weaphits/plasmaboom_old_color.tga
		blendfunc add
                tcMod stretch triangle .6 0.1 0 8
                tcmod rotate 999
                rgbGen wave inversesawtooth 0 1 0 1.5
                rgbGen entity
	}
}

teleporterStars
{
    nopicmip
    nomipmaps
	cull none
	{
		map gfx/misc/stars.jpg
		blendFunc add
		tcMod transform 0.707 -0.707 0.707 0.707 0 0
		tcMod scroll 0 1
		tcMod scale 2 2
		rgbGen entity
	}
}

gfx/2d/hudres/rounded/bar_fill1
{
	nopicmip
	{
		map gfx/2d/hudres/rounded/bar_fill1.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

gfx/2d/hudres/rounded/bar_border1
{
	nopicmip
	{
		map gfx/2d/hudres/rounded/bar_border1.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

gfx/2d/hudres/rounded/bar_fill2
{
	nopicmip
	{
		map gfx/2d/hudres/rounded/bar_fill2.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

gfx/2d/hudres/rounded/bar_border2
{
	nopicmip
	{
		map gfx/2d/hudres/rounded/bar_border2.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}
}

models/players/spawn
{
	deformVertexes wave 100 sin 0 0 0 0
	{
		map textures/effects/quadmapmono.tga
		blendfunc GL_ONE GL_ONE
		tcGen environment
		tcmod rotate 30
		tcmod scroll 1 .1
		rgbGen entity
	}
	{
		map textures/effects/quadmapmono2.tga
		blendfunc GL_ONE GL_ONE
		tcGen environment
		tcmod rotate 30
		tcmod scroll 1 .1
		rgbGen entity
	}
}

sprites/balloonNew2
{
	nomipmaps
	nopicmip
	{
		map sprites/balloonNew.tga
		blendfunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}



//
// powerup icons
//
icons/envirosuit
{
	nopicmip
	{
		map icons/envirosuit.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}
icons/quad
{
	nopicmip
	{
		map icons/quad.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}
icons/haste
{
	nopicmip
	{
		map icons/haste.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}
icons/invis
{
	nopicmip
	{
		map icons/invis.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}
icons/regen
{
	nopicmip
	{
		map icons/regen.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}
icons/flight
{
	nopicmip
	{
		map icons/flight.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		alphaGen	vertex
	}
}

//===================================================

// killcam: the blinking play icon before "REPLAY"; mipmapped, drawn small
gfx/2d/hudres/killcamReplay
{
	nopicmip
	{
		map gfx/2d/hudres/play.tga
		blendFunc blend
		rgbGen vertex
		alphaGen vertex
	}
}
