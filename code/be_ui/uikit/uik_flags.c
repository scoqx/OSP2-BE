/*
===========================================================================
uik_flags.c - value logic of bitmask rows (UIK_CvarFlags)

No drawing and no cvars here: only what a value means and what it becomes.
How a bitmask turns its feature on differs from cvar to cvar, see uikFlagSet_t.
===========================================================================
*/

#include "uik_private.h"

static int uik_FlagsNorm(const uikFlagSet_t* set, int v)
{
	return (set->alias && v == set->alias) ? set->aliasAs : v;
}

/* the feature works with this value */
qboolean UIK_FlagsOn(const uikFlagSet_t* set, int v)
{
	v = uik_FlagsNorm(set, v);
	return (set->active ? (v & set->active) : v) ? qtrue : qfalse;
}

/* the bit is checked in the list */
qboolean UIK_FlagsHas(const uikFlagSet_t* set, int v, int index)
{
	v = uik_FlagsNorm(set, v);
	if (set->inverted)
	{
		return (v & set->flags[index].bit) ? qfalse : qtrue;
	}
	/* bit 0: the "All" option of a filter, nothing is chosen */
	return (set->flags[index].bit ? (v & set->flags[index].bit) : !v) ? qtrue : qfalse;
}

/* keeps the "just on" bit right for the chosen options */
static int uik_FlagsBase(const uikFlagSet_t* set, int v)
{
	if (!set->base)
	{
		return v;
	}
	return (v & set->replaces) ? (v & ~set->base) : (v | set->base);
}

/* one option clicked in the list; bits the list does not know stay */
int UIK_FlagsToggle(const uikFlagSet_t* set, int v, int index)
{
	const uikFlag_t* f = &set->flags[index];
	qboolean         wasOn = UIK_FlagsOn(set, v);

	v = uik_FlagsNorm(set, v);
	if (!f->bit)
	{
		return 0;
	}
	if (v & f->bit)
	{
		v &= ~f->bit;
		/* the last option is gone: "just on" if there is such a bit, else off */
		return wasOn ? uik_FlagsBase(set, v) : v;
	}

	v = (v & ~f->clears) | f->bit;
	v = uik_FlagsBase(set, v);
	if (!UIK_FlagsOn(set, v))
	{
		/* the option alone does nothing: what it needs comes along */
		v |= set->onValue & set->active;
	}
	return v;
}

/* the checkbox turned on; saved: the player's value from before, 0 - none */
int UIK_FlagsTurnOn(const uikFlagSet_t* set, int v, int saved)
{
	if (saved && UIK_FlagsOn(set, saved))
	{
		return saved;
	}
	return v | set->onValue;
}
