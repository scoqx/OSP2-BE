# qagame: OSP server module

Restored OSP Tourney DM/CA/CTF 1.03a qagame, copied from xq3osp (`xq3osp-main/src/game`,
byte-identical to the shipped `zz-osp-server3a.pk3` QVM) on 28.11.2026.

Changes from xq3osp:

- version letter `a` -> `be`: `OSP_SERVER_VERSION` / `OSP_SERVER_GAMEVERSION` in `g_local.h`
  (`gameversion` stays `OSP v1...`, the prefix clients look for);
- `menudef.h` copied here from `xq3osp-main/src/ui`, includes point to it;
- missiles carry their owner in `s.otherEntityNum` (grenades also the team in `s.generic1`),
  as ruthless does: the OSP2-BE client predicts and nudges its own missiles by it;
- damage plums from ruthless: `g_damagePlums` (default 1), `EV_DAMAGEPLUM` (83), sent only to
  OSP2-BE clients (`osp_client` has `1008_OSP2_be`) with `cg_damagePlums`, filtered by their
  `cg_damagePlumsWeapons`; shotgun pellets summed into one plum per target;
- team proxy from ruthless (`g_osp2be.c`, `g_teamProxy`, default 1): `CS_OSP2BE_SUPPORTED`
  (887) = 1 so OSP2-BE clients send `beinfo`; opted-in clients get lean `ET_PLAYER` entities
  (`TEAM_PROXY_MARKER` 667) of out-of-PVS teammates (spectators: everyone), sent with
  `SVF_CLIENTMASK | SVF_BROADCAST`; off when `sv_maxclients` > 32 or on id's 1.32 engine
  (no `SVF_CLIENTMASK`);
- q3dm0 bot spawn loop fix from OSP2 (snems/OSP2 e7c4bb0): FL_NO_BOTS is ignored after 64 tries.

Own bg_* files: this module does not use `code/game`. Built as
`<build>/Release/osp/vm/qagame.qvm`, packed into `osp/zz-osp-pak8be.pk3` with cgame and ui
(cmake option `BUILD_QAGAME`).
