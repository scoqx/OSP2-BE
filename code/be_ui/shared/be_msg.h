/*
===========================================================================
be_msg.h - read-only Quake 3 network message decoder for demos

Compiled into ui and cgame. Only what is needed to walk a .dm_68 file:
bit reading through the static Huffman tree (be_huff_table.h), strings and
the entity / playerstate delta readers. Based on ioquake3 qcommon/msg.c.
===========================================================================
*/

#ifndef BE_MSG_H
#define BE_MSG_H

#define BEMSG_MAXLEN 16384     /* MAX_MSGLEN of the engine */

/* svc_ops_e of the engine */
#define BEMSG_SVC_BAD           0
#define BEMSG_SVC_NOP           1
#define BEMSG_SVC_GAMESTATE     2
#define BEMSG_SVC_CONFIGSTRING  3
#define BEMSG_SVC_BASELINE      4
#define BEMSG_SVC_SERVERCOMMAND 5
#define BEMSG_SVC_DOWNLOAD      6
#define BEMSG_SVC_SNAPSHOT      7
#define BEMSG_SVC_EOF           8

typedef struct
{
	const byte* data;
	int         cursize;
	int         readcount;
	int         bit;
	qboolean    oob;
} beMsg_t;

void        BEMsg_Init(beMsg_t* msg, const byte* data, int length);
void        BEMsg_Bitstream(beMsg_t* msg);
/* past the end of the message: every read after that returns 0 / -1 */
#define     BEMsg_Overflowed(msg) ((msg)->readcount > (msg)->cursize)

int         BEMsg_ReadBits(beMsg_t* msg, int bits);
int         BEMsg_ReadByte(beMsg_t* msg);
int         BEMsg_ReadShort(beMsg_t* msg);
int         BEMsg_ReadLong(beMsg_t* msg);
/* static buffers, valid until the next call of the same function */
const char* BEMsg_ReadString(beMsg_t* msg);
const char* BEMsg_ReadBigString(beMsg_t* msg);
void        BEMsg_ReadData(beMsg_t* msg, void* data, int len);

/* qfalse: bad data (field count out of range) */
qboolean    BEMsg_ReadDeltaEntity(beMsg_t* msg, const entityState_t* from, entityState_t* to, int number);
qboolean    BEMsg_ReadDeltaPlayerstate(beMsg_t* msg, const playerState_t* from, playerState_t* to);

#endif
