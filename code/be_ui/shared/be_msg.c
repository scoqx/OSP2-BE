/*
===========================================================================
be_msg.c - read-only Quake 3 network message decoder for demos

Based on ioquake3 code/qcommon/msg.c (GPL v2+), Copyright (C) 1999-2005
Id Software, Inc. Only the read path; the Huffman tree is the fixed one
from be_huff_table.h, so there is no MSG_initHuffman at runtime.
===========================================================================
*/

#include "../../qcommon/q_shared.h"
#include "be_msg.h"
#include "be_huff_table.h"

#define BEMSG_FLOAT_INT_BITS 13
#define BEMSG_FLOAT_INT_BIAS (1 << (BEMSG_FLOAT_INT_BITS - 1))

void BEMsg_Init(beMsg_t* msg, const byte* data, int length)
{
	msg->data      = data;
	msg->cursize   = length;
	msg->readcount = 0;
	msg->bit       = 0;
	msg->oob       = qfalse;
}

void BEMsg_Bitstream(beMsg_t* msg)
{
	msg->oob = qfalse;
}

/* one symbol of the static tree; *bit past maxbit: end of data */
static int BEMsg_HuffSymbol(const byte* data, int* bit, int maxbit)
{
	int node = 0;
	int b    = *bit;
	int c;

	for (;;)
	{
		if (b >= maxbit)
		{
			*bit = maxbit + 1;
			return 0;
		}
		c = be_huffTree[node][(data[b >> 3] >> (b & 7)) & 1];
		++b;
		if (c < 0)
		{
			*bit = b;
			c = -c - 1;
			return c > 255 ? 0 : c;   /* NYT is never sent */
		}
		node = c;
	}
}

int BEMsg_ReadBits(beMsg_t* msg, int bits)
{
	int      value = 0;
	int      nbits;
	int      i;
	int      get;
	qboolean sgn;

	if (msg->readcount > msg->cursize)
	{
		return 0;
	}

	if (bits < 0)
	{
		bits = -bits;
		sgn  = qtrue;
	}
	else
	{
		sgn = qfalse;
	}

	if (msg->oob)
	{
		const byte* p = msg->data + msg->readcount;

		if (msg->readcount + (bits >> 3) > msg->cursize)
		{
			msg->readcount = msg->cursize + 1;
			return 0;
		}
		if (bits == 8)
		{
			value = p[0];
		}
		else if (bits == 16)
		{
			value = (short)(p[0] | (p[1] << 8));
		}
		else
		{
			value = p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24);
		}
		msg->readcount += bits >> 3;
		msg->bit += bits;
	}
	else
	{
		const int maxbit = msg->cursize << 3;

		nbits = bits & 7;
		if (nbits)
		{
			if (msg->bit + nbits > maxbit)
			{
				msg->readcount = msg->cursize + 1;
				return 0;
			}
			for (i = 0; i < nbits; i++)
			{
				value |= ((msg->data[msg->bit >> 3] >> (msg->bit & 7)) & 1) << i;
				msg->bit++;
			}
			bits -= nbits;
		}
		for (i = 0; i < bits; i += 8)
		{
			get = BEMsg_HuffSymbol(msg->data, &msg->bit, maxbit);
			value = (int)((unsigned int)value | ((unsigned int)get << (i + nbits)));
			if (msg->bit > maxbit)
			{
				msg->readcount = msg->cursize + 1;
				return 0;
			}
		}
		msg->readcount = (msg->bit >> 3) + 1;
		bits += nbits;
	}

	if (sgn && bits > 0 && bits < 32)
	{
		if (value & (1 << (bits - 1)))
		{
			value |= -1 ^ ((1 << bits) - 1);
		}
	}
	return value;
}

int BEMsg_ReadByte(beMsg_t* msg)
{
	int c = (unsigned char)BEMsg_ReadBits(msg, 8);
	if (msg->readcount > msg->cursize)
	{
		c = -1;
	}
	return c;
}

int BEMsg_ReadShort(beMsg_t* msg)
{
	int c = (short)BEMsg_ReadBits(msg, 16);
	if (msg->readcount > msg->cursize)
	{
		c = -1;
	}
	return c;
}

int BEMsg_ReadLong(beMsg_t* msg)
{
	int c = BEMsg_ReadBits(msg, 32);
	if (msg->readcount > msg->cursize)
	{
		c = -1;
	}
	return c;
}

static void BEMsg_ReadStringTo(beMsg_t* msg, char* out, int size)
{
	int l = 0;
	int c;

	do
	{
		c = BEMsg_ReadByte(msg);
		if (c == -1 || c == 0)
		{
			break;
		}
		if (c == '%')
		{
			c = '.';
		}
		out[l++] = (char)c;
	}
	while (l < size - 1);
	out[l] = 0;
}

const char* BEMsg_ReadString(beMsg_t* msg)
{
	static char string[MAX_STRING_CHARS];
	BEMsg_ReadStringTo(msg, string, sizeof(string));
	return string;
}

const char* BEMsg_ReadBigString(beMsg_t* msg)
{
	static char string[BIG_INFO_STRING];
	BEMsg_ReadStringTo(msg, string, sizeof(string));
	return string;
}

void BEMsg_ReadData(beMsg_t* msg, void* data, int len)
{
	int i;
	for (i = 0; i < len; i++)
	{
		((byte*)data)[i] = (byte)BEMsg_ReadByte(msg);
	}
}

/*
=============================================================================
delta entity / playerstate
=============================================================================
*/

typedef struct
{
	int offset;
	int bits;       /* 0 = float */
} beNetField_t;

#define BE_NETF(x) { (int)(size_t)&((entityState_t*)0)->x
#define BE_PSF(x)  { (int)(size_t)&((playerState_t*)0)->x

static const beNetField_t be_entityStateFields[] =
{
	BE_NETF(pos.trTime), 32 },
	BE_NETF(pos.trBase[0]), 0 },
	BE_NETF(pos.trBase[1]), 0 },
	BE_NETF(pos.trDelta[0]), 0 },
	BE_NETF(pos.trDelta[1]), 0 },
	BE_NETF(pos.trBase[2]), 0 },
	BE_NETF(apos.trBase[1]), 0 },
	BE_NETF(pos.trDelta[2]), 0 },
	BE_NETF(apos.trBase[0]), 0 },
	BE_NETF(event), 10 },
	BE_NETF(angles2[1]), 0 },
	BE_NETF(eType), 8 },
	BE_NETF(torsoAnim), 8 },
	BE_NETF(eventParm), 8 },
	BE_NETF(legsAnim), 8 },
	BE_NETF(groundEntityNum), GENTITYNUM_BITS },
	BE_NETF(pos.trType), 8 },
	BE_NETF(eFlags), 19 },
	BE_NETF(otherEntityNum), GENTITYNUM_BITS },
	BE_NETF(weapon), 8 },
	BE_NETF(clientNum), 8 },
	BE_NETF(angles[1]), 0 },
	BE_NETF(pos.trDuration), 32 },
	BE_NETF(apos.trType), 8 },
	BE_NETF(origin[0]), 0 },
	BE_NETF(origin[1]), 0 },
	BE_NETF(origin[2]), 0 },
	BE_NETF(solid), 24 },
	BE_NETF(powerups), MAX_POWERUPS },
	BE_NETF(modelindex), 8 },
	BE_NETF(otherEntityNum2), GENTITYNUM_BITS },
	BE_NETF(loopSound), 8 },
	BE_NETF(generic1), 8 },
	BE_NETF(origin2[2]), 0 },
	BE_NETF(origin2[0]), 0 },
	BE_NETF(origin2[1]), 0 },
	BE_NETF(modelindex2), 8 },
	BE_NETF(angles[0]), 0 },
	BE_NETF(time), 32 },
	BE_NETF(apos.trTime), 32 },
	BE_NETF(apos.trDuration), 32 },
	BE_NETF(apos.trBase[2]), 0 },
	BE_NETF(apos.trDelta[0]), 0 },
	BE_NETF(apos.trDelta[1]), 0 },
	BE_NETF(apos.trDelta[2]), 0 },
	BE_NETF(time2), 32 },
	BE_NETF(angles[2]), 0 },
	BE_NETF(angles2[0]), 0 },
	BE_NETF(angles2[2]), 0 },
	BE_NETF(constantLight), 32 },
	BE_NETF(frame), 16 }
};

static const beNetField_t be_playerStateFields[] =
{
	BE_PSF(commandTime), 32 },
	BE_PSF(origin[0]), 0 },
	BE_PSF(origin[1]), 0 },
	BE_PSF(bobCycle), 8 },
	BE_PSF(velocity[0]), 0 },
	BE_PSF(velocity[1]), 0 },
	BE_PSF(viewangles[1]), 0 },
	BE_PSF(viewangles[0]), 0 },
	BE_PSF(weaponTime), -16 },
	BE_PSF(origin[2]), 0 },
	BE_PSF(velocity[2]), 0 },
	BE_PSF(legsTimer), 8 },
	BE_PSF(pm_time), -16 },
	BE_PSF(eventSequence), 16 },
	BE_PSF(torsoAnim), 8 },
	BE_PSF(movementDir), 4 },
	BE_PSF(events[0]), 8 },
	BE_PSF(legsAnim), 8 },
	BE_PSF(events[1]), 8 },
	BE_PSF(pm_flags), 16 },
	BE_PSF(groundEntityNum), GENTITYNUM_BITS },
	BE_PSF(weaponstate), 4 },
	BE_PSF(eFlags), 16 },
	BE_PSF(externalEvent), 10 },
	BE_PSF(gravity), 16 },
	BE_PSF(speed), 16 },
	BE_PSF(delta_angles[1]), 16 },
	BE_PSF(externalEventParm), 8 },
	BE_PSF(viewheight), -8 },
	BE_PSF(damageEvent), 8 },
	BE_PSF(damageYaw), 8 },
	BE_PSF(damagePitch), 8 },
	BE_PSF(damageCount), 8 },
	BE_PSF(generic1), 8 },
	BE_PSF(pm_type), 8 },
	BE_PSF(delta_angles[0]), 16 },
	BE_PSF(delta_angles[2]), 16 },
	BE_PSF(torsoTimer), 12 },
	BE_PSF(eventParms[0]), 8 },
	BE_PSF(eventParms[1]), 8 },
	BE_PSF(clientNum), 8 },
	BE_PSF(weapon), 5 },
	BE_PSF(viewangles[2]), 0 },
	BE_PSF(grapplePoint[0]), 0 },
	BE_PSF(grapplePoint[1]), 0 },
	BE_PSF(grapplePoint[2]), 0 },
	BE_PSF(jumppad_ent), GENTITYNUM_BITS },
	BE_PSF(loopSound), 16 }
};

#define BE_NUM_ES_FIELDS ((int)(sizeof(be_entityStateFields) / sizeof(be_entityStateFields[0])))
#define BE_NUM_PS_FIELDS ((int)(sizeof(be_playerStateFields) / sizeof(be_playerStateFields[0])))

qboolean BEMsg_ReadDeltaEntity(beMsg_t* msg, const entityState_t* from, entityState_t* to, int number)
{
	const beNetField_t* field;
	const int* fromF;
	int*       toF;
	int        i, lc, trunc;

	/* remove */
	if (BEMsg_ReadBits(msg, 1) == 1)
	{
		memset(to, 0, sizeof(*to));
		to->number = MAX_GENTITIES - 1;
		return qtrue;
	}

	/* no delta */
	if (BEMsg_ReadBits(msg, 1) == 0)
	{
		*to = *from;
		to->number = number;
		return qtrue;
	}

	lc = BEMsg_ReadByte(msg);
	if (lc > BE_NUM_ES_FIELDS || lc < 0)
	{
		return qfalse;
	}

	to->number = number;

	for (i = 0, field = be_entityStateFields; i < BE_NUM_ES_FIELDS; i++, field++)
	{
		fromF = (const int*)((const byte*)from + field->offset);
		toF   = (int*)((byte*)to + field->offset);

		if (i >= lc || !BEMsg_ReadBits(msg, 1))
		{
			*toF = *fromF;
		}
		else if (field->bits == 0)
		{
			if (BEMsg_ReadBits(msg, 1) == 0)
			{
				*(float*)toF = 0.0f;
			}
			else if (BEMsg_ReadBits(msg, 1) == 0)
			{
				trunc = BEMsg_ReadBits(msg, BEMSG_FLOAT_INT_BITS) - BEMSG_FLOAT_INT_BIAS;
				*(float*)toF = (float)trunc;
			}
			else
			{
				*toF = BEMsg_ReadBits(msg, 32);
			}
		}
		else
		{
			if (BEMsg_ReadBits(msg, 1) == 0)
			{
				*toF = 0;
			}
			else
			{
				*toF = BEMsg_ReadBits(msg, field->bits);
			}
		}
	}
	return qtrue;
}

qboolean BEMsg_ReadDeltaPlayerstate(beMsg_t* msg, const playerState_t* from, playerState_t* to)
{
	static playerState_t dummy;
	const beNetField_t* field;
	const int* fromF;
	int*       toF;
	int        i, lc, trunc, bits;

	if (!from)
	{
		memset(&dummy, 0, sizeof(dummy));
		from = &dummy;
	}
	*to = *from;

	lc = BEMsg_ReadByte(msg);
	if (lc > BE_NUM_PS_FIELDS || lc < 0)
	{
		return qfalse;
	}

	for (i = 0, field = be_playerStateFields; i < lc; i++, field++)
	{
		fromF = (const int*)((const byte*)from + field->offset);
		toF   = (int*)((byte*)to + field->offset);

		if (!BEMsg_ReadBits(msg, 1))
		{
			*toF = *fromF;
		}
		else if (field->bits == 0)
		{
			if (BEMsg_ReadBits(msg, 1) == 0)
			{
				trunc = BEMsg_ReadBits(msg, BEMSG_FLOAT_INT_BITS) - BEMSG_FLOAT_INT_BIAS;
				*(float*)toF = (float)trunc;
			}
			else
			{
				*toF = BEMsg_ReadBits(msg, 32);
			}
		}
		else
		{
			*toF = BEMsg_ReadBits(msg, field->bits);
		}
	}

	/* arrays */
	if (BEMsg_ReadBits(msg, 1))
	{
		if (BEMsg_ReadBits(msg, 1))
		{
			bits = BEMsg_ReadBits(msg, MAX_STATS);
			for (i = 0; i < MAX_STATS; i++)
			{
				if (bits & (1 << i))
				{
					to->stats[i] = BEMsg_ReadShort(msg);
				}
			}
		}
		if (BEMsg_ReadBits(msg, 1))
		{
			bits = BEMsg_ReadBits(msg, MAX_PERSISTANT);
			for (i = 0; i < MAX_PERSISTANT; i++)
			{
				if (bits & (1 << i))
				{
					to->persistant[i] = BEMsg_ReadShort(msg);
				}
			}
		}
		if (BEMsg_ReadBits(msg, 1))
		{
			bits = BEMsg_ReadBits(msg, MAX_WEAPONS);
			for (i = 0; i < MAX_WEAPONS; i++)
			{
				if (bits & (1 << i))
				{
					to->ammo[i] = BEMsg_ReadShort(msg);
				}
			}
		}
		if (BEMsg_ReadBits(msg, 1))
		{
			bits = BEMsg_ReadBits(msg, MAX_POWERUPS);
			for (i = 0; i < MAX_POWERUPS; i++)
			{
				if (bits & (1 << i))
				{
					to->powerups[i] = BEMsg_ReadLong(msg);
				}
			}
		}
	}
	return qtrue;
}
