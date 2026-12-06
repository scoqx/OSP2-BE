#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <memory>
#include <random>
#include <vector>

#include <cgame/cg_local.h>

// the engine traps of the native build go through this pointer, see cg_syscalls.c
extern "C" void dllEntry(int (QDECL* syscallptr)(int arg, ...));

namespace
{
  const float ROOT2 = 1.41421356f;
  /* the radius comes back from the corners of a square in single precision: a bound may be crossed by that much */
  const float EDGE = 0.02f;
  const float BLAST = 500.0f;
  const int BODY = 7;

  /* What cg_gibs.c knows of the nine pieces, in its order: head, abdomen, arm, chest, fist, foot, forearm,
     intestine, leg. The handles World gives their models, the size a blast throws them by, where they sit in a
     standing body (the height as a share of 56 from 24 below the origin; to the right and to the front as
     shares of 15), and how they hang in the body (pitch and roll, degrees). */
  const int PIECE_MODELS = 1001;
  const float PIECE_SIZE[9] = {0.7f, 1.2f, 1.0f, 1.3f, 0.5f, 0.7f, 0.8f, 0.5f, 1.2f};
  const float PIECE_SPEED[9] = {1.24f, 0.94f, 1.04f, 0.91f, 1.46f, 1.24f, 1.15f, 1.46f, 0.94f};
  const float PIECE_UP[9] = {0.95f, 0.62f, 0.65f, 0.80f, 0.47f, 0.06f, 0.55f, 0.55f, 0.30f};
  const float PIECE_SIDE[9] = {0.0f, 0.0f, 0.75f, 0.0f, 0.7f, -0.5f, -0.7f, 0.0f, 0.45f};
  const float PIECE_FRONT[9] = {0.2f, 0.0f, 0.0f, 0.0f, 0.15f, 0.4f, 0.1f, 0.0f, 0.0f};
  const float PIECE_PITCH[9] = {0.0f, 0.0f, 45.0f, 0.0f, -80.0f, -45.0f, -75.0f, -15.0f, 15.0f};
  const float PIECE_ROLL[9] = {0.0f, 0.0f, 70.0f, 0.0f, 0.0f, 0.0f, -90.0f, -30.0f, 0.0f};

  int pieceOf(const localEntity_t* le)
  {
    return le->refEntity.hModel - PIECE_MODELS;
  }

  /* a quad handed to the renderer for a stain: its center and its radius */
  struct Stain
  {
    vec3_t center {};
    float radius = 0.0f;
  };

  std::vector<Stain> stains;

  /* the sprites handed to the renderer since the last clear */
  std::vector<refEntity_t> added;

  /* what the world answers: a wall on the way of a blast, everything solid to a point */
  bool wall = false;
  bool solid = false;

  int QDECL testSyscall(int arg, ...)
  {
    va_list ap;
    va_start(ap, arg);

    if (arg == CG_R_ADDREFENTITYTOSCENE)
    {
      const refEntity_t* re = va_arg(ap, const refEntity_t*);
      va_end(ap);
      added.push_back(*re);
      return 0;
    }
    if (arg == CG_CM_POINTCONTENTS)
    {
      va_end(ap);
      return solid ? CONTENTS_SOLID : 0;
    }
    if (arg == CG_CM_BOXTRACE)
    {
      trace_t* results = va_arg(ap, trace_t*);
      const float* start = va_arg(ap, const float*);
      const float* end = va_arg(ap, const float*);
      va_end(ap);
      *results = trace_t {};
      if (wall)
      {
        results->fraction = 0.5f;
        // a floor
        VectorSet(results->plane.normal, 0.0f, 0.0f, 1.0f);
        for (int k = 0; k < 3; k++)
        {
          results->endpos[k] = (start[k] + end[k]) * 0.5f;
        }
      }
      else
      {
        results->fraction = 1.0f;
        for (int k = 0; k < 3; k++)
        {
          results->endpos[k] = end[k];
        }
      }
      return 0;
    }
    if (arg != CG_CM_MARKFRAGMENTS)
    {
      va_end(ap);
      FAIL("cg_gibs: unexpected syscall " << arg);
    }
    va_arg(ap, int);
    const vec3_t* points = va_arg(ap, const vec3_t*);
    va_end(ap);

    // CG_ImpactMark sends the corners of the square: the first and the third lie across
    Stain s;
    for (int k = 0; k < 3; k++)
    {
      s.center[k] = (points[0][k] + points[2][k]) * 0.5f;
    }
    const float across = std::hypot(points[2][0] - points[0][0], points[2][1] - points[0][1], points[2][2] - points[0][2]);
    s.radius = across / (2.0f * ROOT2);
    stains.push_back(s);
    return 0;
  }

  /* puts back what a case changes */
  struct Restore
  {
    snapshot_t* cgSnap = cg.snap;
    snapshot_t* cgNextSnap = cg.nextSnap;
    int cgTime = cg.time;
    int cgFrameTime = cg.frametime;
    int cgGibs = cg_gibs.integer;
    int comBlood = com_blood.integer;
    int addMarks = cg_addMarks.integer;
    qhandle_t freezeShader = cgs.media.freezeShader;
    qhandle_t models[10] = {
      cgs.media.gibSkull, cgs.media.gibBrain, cgs.media.gibAbdomen, cgs.media.gibArm, cgs.media.gibChest,
      cgs.media.gibFist, cgs.media.gibFoot, cgs.media.gibForearm, cgs.media.gibIntestine, cgs.media.gibLeg};
    qhandle_t brassModel = cgs.media.machinegunBrassModel;

    ~Restore()
    {
      cg.snap = cgSnap;
      cg.nextSnap = cgNextSnap;
      cg.time = cgTime;
      cg.frametime = cgFrameTime;
      cg_gibs.integer = cgGibs;
      com_blood.integer = comBlood;
      cg_addMarks.integer = addMarks;
      cgs.media.freezeShader = freezeShader;
      cgs.media.gibSkull = models[0];
      cgs.media.gibBrain = models[1];
      cgs.media.gibAbdomen = models[2];
      cgs.media.gibArm = models[3];
      cgs.media.gibChest = models[4];
      cgs.media.gibFist = models[5];
      cgs.media.gibFoot = models[6];
      cgs.media.gibForearm = models[7];
      cgs.media.gibIntestine = models[8];
      cgs.media.gibLeg = models[9];
      cgs.media.machinegunBrassModel = brassModel;
      wall = false;
      solid = false;
    }
  };

  /* the snapshot of the gibbing and the one before it */
  struct World
  {
    Restore restore;
    // too big for the stack
    std::unique_ptr<snapshot_t> now = std::make_unique<snapshot_t>();
    std::unique_ptr<snapshot_t> before = std::make_unique<snapshot_t>();
    // the newest snapshot, cg.nextSnap: the one our own gibbing comes with
    std::unique_ptr<snapshot_t> later = std::make_unique<snapshot_t>();

    World()
    {
      dllEntry(&testSyscall);
      stains.clear();
      added.clear();
      wall = false;
      solid = false;
      CG_InitLocalEntities();
      // no shader is registered here, and none of the pieces is frozen
      cgs.media.freezeShader = 777;
      // the models of the pieces are told apart by their number
      cgs.media.gibSkull = PIECE_MODELS;
      cgs.media.gibBrain = PIECE_MODELS;
      cgs.media.gibAbdomen = PIECE_MODELS + 1;
      cgs.media.gibArm = PIECE_MODELS + 2;
      cgs.media.gibChest = PIECE_MODELS + 3;
      cgs.media.gibFist = PIECE_MODELS + 4;
      cgs.media.gibFoot = PIECE_MODELS + 5;
      cgs.media.gibForearm = PIECE_MODELS + 6;
      cgs.media.gibIntestine = PIECE_MODELS + 7;
      cgs.media.gibLeg = PIECE_MODELS + 8;
      cgs.media.machinegunBrassModel = 2001;
      now->serverTime = 20000;
      before->serverTime = 19992;
      before->ps.clientNum = 0;
      cg.snap = now.get();
      cg.nextSnap = nullptr;
      later->serverTime = 20008;
      cg.time = 20000;
      cg.frametime = 8;
      com_blood.integer = 1;
      cg_gibs.integer = 1;
      cg_addMarks.integer = 1;
    }

    entityState_t& add(snapshot_t& snap)
    {
      entityState_t& es = snap.entities[snap.numEntities++];
      es = entityState_t {};
      es.number = 100 + snap.numEntities;
      return es;
    }

    /* the body flew at this speed in the snapshot before the one of the gibbing */
    void bodyFlew(const vec3_t speed)
    {
      before->numEntities = 0;
      entityState_t& es = add(*before);
      es.number = BODY;
      es.eType = ET_PLAYER;
      es.pos.trType = TR_INTERPOLATE;
      VectorCopy(speed, es.pos.trDelta);
      CG_GibsBodiesLeaving(before.get());
    }

    /* the snapshot before is left without the body: nothing is known of its speed */
    void bodyUnknown()
    {
      CG_GibsBodiesLeaving(before.get());
    }

    /* the missile of the gibbing as the server leaves it: a general entity with the event of its impact */
    entityState_t& blast(int event, int weapon, const vec3_t at, const vec3_t flight, int hit)
    {
      return blastIn(*now, event, weapon, at, flight, hit);
    }

    entityState_t& blastIn(snapshot_t& snap, int event, int weapon, const vec3_t at, const vec3_t flight, int hit)
    {
      entityState_t& es = add(snap);
      es.eType = ET_GENERAL;
      es.event = event;
      es.weapon = weapon;
      es.otherEntityNum = hit;
      es.pos.trType = TR_LINEAR;
      VectorCopy(at, es.pos.trBase);
      VectorCopy(flight, es.pos.trDelta);
      return es;
    }

    /* a player standing at org in the snapshot of the event */
    entityState_t& player(int num, const vec3_t org, int legs = LEGS_IDLE)
    {
      entityState_t& es = add(*now);
      es.number = num;
      es.eType = ET_PLAYER;
      es.legsAnim = legs;
      es.pos.trType = TR_INTERPOLATE;
      VectorCopy(org, es.pos.trBase);
      return es;
    }

    /* the rail of the gibbing: from the muzzle to where the beam stopped */
    entityState_t& rail(const vec3_t from, const vec3_t to)
    {
      entityState_t& es = add(*now);
      es.eType = static_cast<entityType_t>(ET_EVENTS + static_cast<int>(EV_RAILTRAIL));
      VectorCopy(from, es.origin2);
      VectorCopy(to, es.pos.trBase);
      return es;
    }

    std::vector<localEntity_t*> pieces() const
    {
      std::vector<localEntity_t*> out;
      for (localEntity_t* le = cg_activeLocalEntities.next; le != &cg_activeLocalEntities; le = le->next)
      {
        if (le->leType == LE_FRAGMENT)
        {
          out.push_back(le);
        }
      }
      return out;
    }

    /* the nine pieces of the body at origin, standing and looking along x, unless its legs say otherwise.
       What the engine hands the event on is a state with the number of the body; for our own player that is
       the state of the frame before, with the speed before the hit. */
    std::vector<localEntity_t*> burst(const vec3_t origin, const vec3_t handedSpeed, int legs = LEGS_IDLE, float yaw = 0.0f)
    {
      vec3_t at;
      entityState_t es = entityState_t {};
      es.number = BODY;
      es.event = EV_GIB_PLAYER;
      es.eType = ET_INVISIBLE;
      es.legsAnim = legs;
      es.apos.trBase[YAW] = yaw;
      VectorCopy(origin, es.pos.trBase);
      VectorCopy(handedSpeed, es.pos.trDelta);
      VectorCopy(origin, at);
      CG_InitLocalEntities();
      CG_LaunchGibs(at, &es);
      const auto out = pieces();
      REQUIRE(out.size() == 9);
      return out;
    }

    /* our own gibbing: the player state of the newest snapshot carries the event, the body flew at preSpeed in the
       snapshot before, and the server has already pushed it in the newest one */
    void own(const vec3_t origin, const vec3_t serverSpeed, const vec3_t preSpeed)
    {
      later->numEntities = 0;
      later->ps.clientNum = BODY;
      later->ps.externalEvent = EV_GIB_PLAYER;
      VectorCopy(origin, later->ps.origin);
      VectorCopy(serverSpeed, later->ps.velocity);
      now->ps.clientNum = BODY;
      VectorCopy(preSpeed, now->ps.velocity);
      cg.nextSnap = later.get();
    }
  };

  bool isFinite(const vec3_t v)
  {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
  }

  /* the piece flies at base give or take the burst, 250 on every axis */
  void checkAround(const localEntity_t* le, const vec3_t base)
  {
    for (int k = 0; k < 3; k++)
    {
      CHECK(le->pos.trDelta[k] >= base[k] - 250.0f);
      CHECK(le->pos.trDelta[k] <= base[k] + 250.0f);
    }
  }

  /* the piece flies at base, and on the axis it jumps up: 0..500 above the base */
  void checkHopping(const localEntity_t* le, const vec3_t base)
  {
    CHECK(le->pos.trDelta[0] >= base[0] - 250.0f);
    CHECK(le->pos.trDelta[0] <= base[0] + 250.0f);
    CHECK(le->pos.trDelta[1] >= base[1] - 250.0f);
    CHECK(le->pos.trDelta[1] <= base[1] + 250.0f);
    CHECK(le->pos.trDelta[2] >= base[2]);
    CHECK(le->pos.trDelta[2] <= base[2] + 500.0f);
  }

  std::vector<localEntity_t*> ofType(leType_t type)
  {
    std::vector<localEntity_t*> out;
    for (localEntity_t* le = cg_activeLocalEntities.next; le != &cg_activeLocalEntities; le = le->next)
    {
      if (le->leType == type)
      {
        out.push_back(le);
      }
    }
    return out;
  }

  /* the blood a rail knocked out: the hit where the beam went in, and the drops of the stream out of the far side */
  struct RailBlood
  {
    int hits = 0;
    std::vector<localEntity_t*> jet;
  };

  RailBlood railBlood()
  {
    RailBlood out;
    out.hits = (int)ofType(LE_EXPLOSION).size();
    out.jet = ofType(LE_BLOOD_JET);
    return out;
  }

  /* puts back what a case changes beyond the usual: the game type and the teams */
  struct Keep
  {
    gametype_t gametype = cgs.gametype;
    team_t team3 = cgs.clientinfo[3].team;
    team_t team9 = cgs.clientinfo[9].team;

    ~Keep()
    {
      cgs.gametype = gametype;
      cgs.clientinfo[3].team = team3;
      cgs.clientinfo[9].team = team9;
    }
  };

  /* a player number num standing at org, as the client has it now */
  void body(int num, const vec3_t org)
  {
    centity_t& cent = cg_entities[num];

    memset(&cent, 0, sizeof(cent));
    cent.currentValid = qtrue;
    cent.currentState.number = num;
    cent.currentState.eType = ET_PLAYER;
    cent.currentState.legsAnim = LEGS_IDLE;
    VectorCopy(org, cent.lerpOrigin);
  }

  /* puts the bodies back that a case made */
  struct KeepBodies
  {
    centity_t saved3 = cg_entities[3];
    centity_t saved5 = cg_entities[5];
    centity_t saved6 = cg_entities[6];

    ~KeepBodies()
    {
      cg_entities[3] = saved3;
      cg_entities[5] = saved5;
      cg_entities[6] = saved6;
    }
  };

  /* a piece that hits a surface with the normal normal at velocity */
  void stain(localEntity_t& le, const vec3_t velocity, const vec3_t normal)
  {
    trace_t trace {};
    trace.fraction = 0.0f;
    VectorSet(trace.endpos, 1000.0f, 1000.0f, 1000.0f);
    VectorCopy(normal, trace.plane.normal);
    le.pos.trType = TR_GRAVITY;
    le.pos.trTime = cg.time - cg.frametime;
    VectorCopy(velocity, le.pos.trDelta);
    stains.clear();
    CG_GibsBounceMark(&le, &trace);
  }
}

TEST_CASE("Gibs keep the momentum of the body", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {100.0f, -200.0f, 30.0f};
  // a body flying along x
  const vec3_t body = {3000.0f, 0.0f, 0.0f};

  w.bodyUnknown();
  const auto gibs = w.burst(origin, body);
  for (const localEntity_t* le : gibs)
  {
    checkHopping(le, body);
    CHECK(le->pos.trType == TR_GRAVITY);
    CHECK(le->pos.trTime == 20000);
    CHECK(le->startTime == 20000);
    // still the stock piece
    CHECK(le->leMarkType == LEMT_BLOOD);
    CHECK(le->leBounceSoundType == LEBS_BLOOD);
    CHECK(le->bounceFactor == Catch::Approx(0.6f));
  }
}

TEST_CASE("No gibs without blood or gibs", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t body = {1000.0f, 0.0f, 500.0f};
  entityState_t es = entityState_t {};
  es.number = BODY;
  es.event = EV_GIB_PLAYER;
  VectorCopy(body, es.pos.trDelta);

  com_blood.integer = 0;
  CG_InitLocalEntities();
  CG_LaunchGibs(origin, &es);
  CHECK(w.pieces().empty());

  com_blood.integer = 1;
  cg_gibs.integer = 0;
  CG_InitLocalEntities();
  CG_LaunchGibs(origin, &es);
  CHECK(w.pieces().empty());
}

TEST_CASE("The pieces come off the body where they sat", "[cgame][cg_gibs]")
{
  vec3_t origin = {100.0f, -200.0f, 30.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};

  // standing, looking along x (yaw 0): forward is +x, right is -y
  World standing;
  standing.bodyUnknown();
  for (const localEntity_t* le : standing.burst(origin, still))
  {
    const int i = pieceOf(le);
    REQUIRE(i >= 0);
    REQUIRE(i < 9);
    CHECK(le->refEntity.origin[0] == Catch::Approx(origin[0] + 15.0f * PIECE_FRONT[i]));
    CHECK(le->refEntity.origin[1] == Catch::Approx(origin[1] - 15.0f * PIECE_SIDE[i]));
    CHECK(le->refEntity.origin[2] == Catch::Approx(origin[2] - 24.0f + 56.0f * PIECE_UP[i]));
    // the place of the flight is the place it is drawn at
    CHECK(le->pos.trBase[0] == Catch::Approx(le->refEntity.origin[0]));
    CHECK(le->pos.trBase[1] == Catch::Approx(le->refEntity.origin[1]));
    CHECK(le->pos.trBase[2] == Catch::Approx(le->refEntity.origin[2]));
    // inside the box of the body, so in no wall
    CHECK(std::fabs(le->pos.trBase[0] - origin[0]) <= 15.0f + EDGE);
    CHECK(std::fabs(le->pos.trBase[1] - origin[1]) <= 15.0f + EDGE);
    CHECK(le->pos.trBase[2] >= origin[2] - 24.0f - EDGE);
    CHECK(le->pos.trBase[2] <= origin[2] + 32.0f + EDGE);
  }
  // the head on top, then the chest, the abdomen, the leg, the foot on the ground
  std::vector<float> height(9);
  std::vector<vec3_t> place(9);
  for (const localEntity_t* le : standing.pieces())
  {
    height[pieceOf(le)] = le->pos.trBase[2];
    VectorCopy(le->pos.trBase, place[pieceOf(le)]);
  }
  CHECK(height[0] > height[3]);
  CHECK(height[3] > height[1]);
  CHECK(height[1] > height[8]);
  CHECK(height[8] > height[5]);
  CHECK(height[5] < origin[2] - 15.0f);
  // the arm to the right of the body, the forearm to its left
  CHECK(place[2][1] < origin[1]);
  CHECK(place[6][1] > origin[1]);

  // looking along y (yaw 90): forward is +y, right is +x
  World turned;
  turned.bodyUnknown();
  for (const localEntity_t* le : turned.burst(origin, still, LEGS_IDLE, 90.0f))
  {
    const int i = pieceOf(le);
    CHECK(le->pos.trBase[1] == Catch::Approx(origin[1] + 15.0f * PIECE_FRONT[i]));
    CHECK(le->pos.trBase[0] == Catch::Approx(origin[0] + 15.0f * PIECE_SIDE[i]));
  }

  // crouched: the body is 24 tall
  World crouched;
  crouched.bodyUnknown();
  for (const localEntity_t* le : crouched.burst(origin, still, LEGS_IDLECR))
  {
    const int i = pieceOf(le);
    CHECK(le->pos.trBase[2] == Catch::Approx(origin[2] - 24.0f + 24.0f * PIECE_UP[i]));
    CHECK(le->pos.trBase[2] <= origin[2] + EDGE);
  }

  // a corpse that fell on its face lies along where it looked: the head ahead of the feet
  World face;
  face.bodyUnknown();
  for (const localEntity_t* le : face.burst(origin, still, BOTH_DEATH2))
  {
    const int i = pieceOf(le);
    CHECK(le->pos.trBase[0] == Catch::Approx(origin[0] + 56.0f * (PIECE_UP[i] - 0.5f)));
    // on the ground
    CHECK(le->pos.trBase[2] == Catch::Approx(origin[2] - 24.0f + 8.0f + 4.0f * PIECE_FRONT[i]));
  }
  // one that fell on its back: the head behind the feet
  World back;
  back.bodyUnknown();
  for (const localEntity_t* le : back.burst(origin, still, BOTH_DEAD1))
  {
    CHECK(le->pos.trBase[0] == Catch::Approx(origin[0] - 56.0f * (PIECE_UP[pieceOf(le)] - 0.5f)));
  }
  // the end of a corpse in a wall: the piece stays with the body
  World buried;
  buried.bodyUnknown();
  solid = true;
  for (const localEntity_t* le : buried.burst(origin, still, BOTH_DEATH2))
  {
    CHECK(le->pos.trBase[0] == Catch::Approx(origin[0]));
    CHECK(le->pos.trBase[1] == Catch::Approx(origin[1]));
    CHECK(le->pos.trBase[2] == Catch::Approx(origin[2]));
  }
}

TEST_CASE("The pieces turn in flight, by their speed", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};

  w.bodyUnknown();
  for (const localEntity_t* le : w.burst(origin, still, LEGS_IDLE, 30.0f))
  {
    const int i = pieceOf(le);
    REQUIRE(i >= 0);
    CHECK((le->leFlags & LEF_TUMBLE) != 0);
    CHECK(le->angles.trType == TR_LINEAR);
    CHECK(le->angles.trTime == 20000);
    // it starts as it hangs in the body, turned with it
    CHECK(le->angles.trBase[PITCH] == Catch::Approx(PIECE_PITCH[i]));
    CHECK(le->angles.trBase[YAW] == Catch::Approx(30.0f));
    CHECK(le->angles.trBase[ROLL] == Catch::Approx(PIECE_ROLL[i]));
    // the turn is by the speed: one axis at most at the full rate, the others at three eighths of it
    const float turn = 0.7f * VectorLength(le->pos.trDelta);
    int main = 0;
    for (int k = 0; k < 3; k++)
    {
      CHECK(std::fabs(le->angles.trDelta[k]) <= turn + 0.5f);
      if (std::fabs(le->angles.trDelta[k]) > 0.375f * turn + 0.5f)
      {
        main++;
      }
    }
    CHECK(main <= 1);
  }
}

TEST_CASE("A rocket into the body throws the pieces along its flight", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t at = {10.0f, 0.0f, 20.0f};
  const vec3_t flight = {900.0f, 0.0f, 0.0f};
  const vec3_t push = {BLAST, 0.0f, 0.0f};
  const vec3_t before = {0.0f, 320.0f, 0.0f};
  // what the server made of it: its own push is in the speed of the snapshot
  const vec3_t server = {450.0f, 320.0f, 0.0f};

  w.bodyFlew(before);
  w.blast(EV_MISSILE_HIT, WP_ROCKET_LAUNCHER, at, flight, BODY);
  const auto gibs = w.burst(origin, server);

  // by the size of the piece, the pieces together carry the momentum of one body thrown at the push
  double weight = 0.0;
  double momentum = 0.0;
  std::vector<double> alongSum(9, 0.0);
  /* enough bursts for the mean of a piece to stand 150 u/s apart with four sigma to spare */
  const int BURSTS = 120;
  for (int round = 0; round < BURSTS; round++)
  {
    for (const localEntity_t* le : (round == 0) ? gibs : w.burst(origin, server))
    {
      const int i = pieceOf(le);
      REQUIRE(i >= 0);
      // the speed of the body before the hit, the push by the size of the piece, and a burst the same on every axis
      vec3_t base;
      VectorScale(push, PIECE_SPEED[i], base);
      VectorAdd(before, base, base);
      checkAround(le, base);
      CHECK(le->pos.trDelta[2] >= base[2] - 250.0f);
      CHECK(le->pos.trDelta[2] <= base[2] + 250.0f);
      alongSum[i] += le->pos.trDelta[0];
      if (round == 0)
      {
        weight += PIECE_SIZE[i] * PIECE_SIZE[i] * PIECE_SIZE[i];
        momentum += PIECE_SIZE[i] * PIECE_SIZE[i] * PIECE_SIZE[i] * PIECE_SPEED[i];
      }
    }
  }
  CHECK(momentum == Catch::Approx(weight).margin(weight * 0.01));
  // over the bursts, a small piece flies faster than a big one: the fist and the intestine ahead of the chest
  CHECK(alongSum[4] / BURSTS > alongSum[3] / BURSTS + 150.0);
  CHECK(alongSum[7] / BURSTS > alongSum[3] / BURSTS + 150.0);
  CHECK(alongSum[0] / BURSTS > alongSum[1] / BURSTS + 80.0);

  // the body was not in the snapshot before: its speed is the one of the snapshot then
  World v;
  v.bodyUnknown();
  v.blast(EV_MISSILE_HIT, WP_ROCKET_LAUNCHER, at, flight, BODY);
  for (const localEntity_t* le : v.burst(origin, server))
  {
    vec3_t kept;
    VectorScale(push, PIECE_SPEED[pieceOf(le)], kept);
    VectorAdd(server, kept, kept);
    checkAround(le, kept);
  }

  // a snapshot long before does not say how the body flew
  World s;
  s.before->serverTime = 17000;
  s.bodyFlew(before);
  s.blast(EV_MISSILE_HIT, WP_ROCKET_LAUNCHER, at, flight, BODY);
  for (const localEntity_t* le : s.burst(origin, server))
  {
    vec3_t kept;
    VectorScale(push, PIECE_SPEED[pieceOf(le)], kept);
    VectorAdd(server, kept, kept);
    checkAround(le, kept);
  }
}

TEST_CASE("Our own gibbing comes a frame early, with the newest snapshot", "[cgame][cg_gibs]")
{
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t at = {10.0f, 0.0f, 20.0f};
  const vec3_t flight = {900.0f, 0.0f, 0.0f};
  const vec3_t push = {BLAST, 0.0f, 0.0f};
  const vec3_t before = {0.0f, 320.0f, 0.0f};
  // what the server made of it: its own push is in the player state of the newest snapshot
  const vec3_t server = {450.0f, 320.0f, 0.0f};
  // what the engine hands the event on: the state of the frame before
  const vec3_t handed = {0.0f, 320.0f, 0.0f};
  const vec3_t handedPlace = {500.0f, 500.0f, 500.0f};

  // the blast is in the newest snapshot, the speed before the hit in the current one
  World rocket;
  rocket.own(origin, server, before);
  rocket.blastIn(*rocket.later, EV_MISSILE_HIT, WP_ROCKET_LAUNCHER, at, flight, BODY);
  for (const localEntity_t* le : rocket.burst(handedPlace, handed))
  {
    vec3_t base;
    VectorScale(push, PIECE_SPEED[pieceOf(le)], base);
    VectorAdd(before, base, base);
    checkAround(le, base);
    // the body is where the player state has it, not where the state of the frame before had it
    CHECK(le->pos.trBase[0] <= origin[0] + 15.0f + EDGE);
    CHECK(le->pos.trBase[0] >= origin[0] - 15.0f - EDGE);
    CHECK(le->pos.trBase[1] <= origin[1] + 15.0f + EDGE);
    CHECK(le->pos.trBase[1] >= origin[1] - 15.0f - EDGE);
    CHECK(le->pos.trBase[2] >= origin[2] - 24.0f - EDGE);
    CHECK(le->pos.trBase[2] <= origin[2] + 32.0f + EDGE);
  }

  // without a blast the body keeps what the server pushed it with, from the player state
  World plain;
  plain.own(origin, server, before);
  for (const localEntity_t* le : plain.burst(handedPlace, handed))
  {
    checkHopping(le, server);
  }
}

TEST_CASE("A blast next to the body throws the pieces away from it", "[cgame][cg_gibs]")
{
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  const vec3_t flight = {900.0f, 0.0f, 0.0f};
  const vec3_t nothing = {0.0f, 0.0f, 0.0f};

  // the rocket went off on the left, at the feet: the pieces go right and up, away from the blast
  World left;
  left.bodyUnknown();
  const vec3_t atLeft = {-60.0f, 0.0f, -24.0f};
  left.blast(EV_MISSILE_MISS, WP_ROCKET_LAUNCHER, atLeft, flight, 0);
  const auto gibs = left.burst(origin, nothing);
  vec3_t away;
  VectorSubtract(origin, atLeft, away);
  const float len = VectorNormalize2(away, away);
  REQUIRE(len > 60.0f);
  VectorScale(away, BLAST, away);
  for (const localEntity_t* le : gibs)
  {
    vec3_t base;
    VectorScale(away, PIECE_SPEED[pieceOf(le)], base);
    checkAround(le, base);
    // no piece against the blast
    const float along = DotProduct(le->pos.trDelta, away) / BLAST;
    CHECK(along > BLAST * 0.91f - 434.0f);
  }

  // too far to reach the body
  World far;
  far.bodyUnknown();
  const vec3_t farAway = {200.0f, 0.0f, 0.0f};
  far.blast(EV_MISSILE_MISS, WP_ROCKET_LAUNCHER, farAway, flight, 0);
  for (const localEntity_t* le : far.burst(origin, nothing))
  {
    checkHopping(le, nothing);
  }

  // a grenade reaches farther than a rocket, a plasma cell has no blast
  World reach;
  reach.bodyUnknown();
  const vec3_t atEdge = {140.0f, 0.0f, 0.0f};
  reach.blast(EV_MISSILE_MISS, WP_GRENADE_LAUNCHER, atEdge, flight, 0);
  const auto grenade = reach.burst(origin, nothing);
  for (const localEntity_t* le : grenade)
  {
    vec3_t base;
    VectorSet(base, -BLAST, 0.0f, 0.0f);
    VectorScale(base, PIECE_SPEED[pieceOf(le)], base);
    checkAround(le, base);
  }
  World rocket;
  rocket.bodyUnknown();
  rocket.blast(EV_MISSILE_MISS_METAL, WP_ROCKET_LAUNCHER, atEdge, flight, 0);
  for (const localEntity_t* le : rocket.burst(origin, nothing))
  {
    checkHopping(le, nothing);
  }
  World cell;
  cell.bodyUnknown();
  const vec3_t close = {10.0f, 0.0f, 0.0f};
  cell.blast(EV_MISSILE_MISS, WP_PLASMAGUN, close, flight, 0);
  for (const localEntity_t* le : cell.burst(origin, nothing))
  {
    checkHopping(le, nothing);
  }

  // a grenade the body stepped on lies still: it throws straight up
  World mine;
  mine.bodyUnknown();
  entityState_t& stillGrenade = mine.blast(EV_MISSILE_HIT, WP_GRENADE_LAUNCHER, origin, flight, BODY);
  stillGrenade.pos.trType = TR_STATIONARY;
  for (const localEntity_t* le : mine.burst(origin, nothing))
  {
    vec3_t base;
    VectorSet(base, 0.0f, 0.0f, BLAST);
    VectorScale(base, PIECE_SPEED[pieceOf(le)], base);
    checkAround(le, base);
  }
}

TEST_CASE("A rail through the body throws the pieces along its beam", "[cgame][cg_gibs]")
{
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  const vec3_t from = {-500.0f, 10.0f, 0.0f};

  World through;
  through.bodyUnknown();
  through.rail(from, vec3_t {500.0f, 10.0f, 0.0f});
  for (const localEntity_t* le : through.burst(origin, still))
  {
    vec3_t base;
    VectorSet(base, BLAST, 0.0f, 0.0f);
    VectorScale(base, PIECE_SPEED[pieceOf(le)], base);
    checkAround(le, base);
  }

  // the beam missed
  World missed;
  missed.bodyUnknown();
  missed.rail(vec3_t {-500.0f, 60.0f, 0.0f}, vec3_t {500.0f, 60.0f, 0.0f});
  for (const localEntity_t* le : missed.burst(origin, still))
  {
    checkHopping(le, still);
  }

  // the beam stopped before the body
  World shortBeam;
  shortBeam.bodyUnknown();
  shortBeam.rail(from, vec3_t {-50.0f, 10.0f, 0.0f});
  for (const localEntity_t* le : shortBeam.burst(origin, still))
  {
    checkHopping(le, still);
  }

  // a rocket into the body beats a beam next to it
  World both;
  both.bodyUnknown();
  both.rail(vec3_t {-500.0f, 60.0f, 0.0f}, vec3_t {500.0f, 60.0f, 0.0f});
  both.blast(EV_MISSILE_HIT, WP_ROCKET_LAUNCHER, origin, vec3_t {0.0f, 900.0f, 0.0f}, BODY);
  for (const localEntity_t* le : both.burst(origin, still))
  {
    vec3_t base;
    VectorSet(base, 0.0f, BLAST, 0.0f);
    VectorScale(base, PIECE_SPEED[pieceOf(le)], base);
    checkAround(le, base);
  }
}

TEST_CASE("The turn of a piece through a bounce", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {0.0f, 0.0f, 0.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  const vec3_t floorNormal = {0.0f, 0.0f, 1.0f};
  const vec3_t wallNormal = {1.0f, 0.0f, 0.0f};

  // pieces of a body that turn in flight, about to hit something
  const auto gibs = w.burst(origin, still);
  REQUIRE(gibs.size() == 9);
  const vec3_t spin = {300.0f, -200.0f, 100.0f};
  for (localEntity_t* le : gibs)
  {
    le->angles.trType = TR_LINEAR;
    le->angles.trTime = cg.time;
    VectorCopy(spin, le->angles.trDelta);
  }

  // into the floor, fast: it goes on, and the turn goes on from where it is, at three fifths
  localEntity_t& fast = *gibs[0];
  stain(fast, vec3_t {100.0f, 0.0f, -300.0f}, floorNormal);
  CHECK((fast.leFlags & LEF_TUMBLE) != 0);
  CHECK(fast.angles.trType == TR_LINEAR);
  CHECK(fast.angles.trDelta[0] == Catch::Approx(180.0f));
  CHECK(fast.angles.trDelta[1] == Catch::Approx(-120.0f));
  CHECK(fast.angles.trDelta[2] == Catch::Approx(60.0f));

  // into the floor, slow: the flight ends there, and so does the turn: the piece lies as the stock one does
  localEntity_t& slow = *gibs[1];
  VectorSet(slow.refEntity.axis[0], 0.0f, 1.0f, 0.0f);
  VectorSet(slow.refEntity.axis[1], 1.0f, 0.0f, 0.0f);
  VectorSet(slow.refEntity.axis[2], 0.0f, 0.0f, 1.0f);
  stain(slow, vec3_t {100.0f, 0.0f, -50.0f}, floorNormal);
  CHECK((slow.leFlags & LEF_TUMBLE) == 0);
  CHECK(slow.refEntity.axis[0][0] == Catch::Approx(1.0f));
  CHECK(slow.refEntity.axis[0][1] == Catch::Approx(0.0f));
  CHECK(slow.refEntity.axis[1][0] == Catch::Approx(0.0f));
  CHECK(slow.refEntity.axis[1][1] == Catch::Approx(1.0f));
  CHECK(slow.refEntity.axis[2][2] == Catch::Approx(1.0f));

  // into a wall, slow: a wall does not end the flight, nor the turn
  localEntity_t& side = *gibs[2];
  stain(side, vec3_t {-100.0f, 0.0f, -50.0f}, wallNormal);
  CHECK((side.leFlags & LEF_TUMBLE) != 0);
  CHECK(side.angles.trDelta[0] == Catch::Approx(180.0f));

  // brass turns too, but it is no piece of a body: a bounce leaves its turn alone
  localEntity_t& casing = *CG_AllocLocalEntity();
  casing.leType = LE_FRAGMENT;
  casing.refEntity.hModel = cgs.media.machinegunBrassModel;
  casing.leFlags = LEF_TUMBLE | LEF_PLAYER_BRASS;
  casing.leMarkType = LEMT_NONE;
  casing.bounceFactor = 0.4f;
  casing.angles.trType = TR_LINEAR;
  casing.angles.trTime = cg.time;
  VectorCopy(spin, casing.angles.trDelta);
  stain(casing, vec3_t {100.0f, 0.0f, -50.0f}, floorNormal);
  CHECK(casing.angles.trDelta[0] == Catch::Approx(300.0f));
}

TEST_CASE("A blast throws the pieces and the brass that lie in its reach", "[cgame][cg_gibs]")
{
  World w;
  vec3_t origin = {5000.0f, 5000.0f, 0.0f};
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  // a rocket into the floor
  const vec3_t blast = {0.0f, 0.0f, -24.0f};
  const vec3_t up = {0.0f, 0.0f, 1.0f};

  // the pieces of an earlier death, lying around
  std::vector<localEntity_t*> byPiece(9, nullptr);
  for (localEntity_t* le : w.burst(origin, still))
  {
    byPiece[pieceOf(le)] = le;
    le->startTime = cg.time - 1000;
    le->pos.trType = TR_STATIONARY;
    le->pos.trTime = cg.time - 900;
    VectorSet(le->pos.trDelta, 0.0f, 0.0f, 0.0f);
    VectorCopy(origin, le->pos.trBase);
    le->leBounceSoundType = LEBS_NONE;
    le->leMarkType = LEMT_NONE;
    le->endTime = cg.time + 500;
    le->leFlags &= ~LEF_TUMBLE;
  }
  localEntity_t* chest = byPiece[3];
  localEntity_t* leg = byPiece[8];
  localEntity_t* head = byPiece[0];
  VectorSet(chest->pos.trBase, 60.0f, 0.0f, -24.0f);
  VectorSet(leg->pos.trBase, 119.0f, 0.0f, -24.0f);
  VectorSet(head->pos.trBase, 200.0f, 0.0f, -24.0f);
  // one born just now: the burst of this very blast
  localEntity_t* young = byPiece[1];
  VectorSet(young->pos.trBase, 60.0f, 0.0f, -24.0f);
  young->startTime = cg.time;
  // a shell casing
  localEntity_t& casing = *CG_AllocLocalEntity();
  casing.leType = LE_FRAGMENT;
  casing.refEntity.hModel = cgs.media.machinegunBrassModel;
  casing.leFlags = LEF_TUMBLE | LEF_PLAYER_BRASS;
  casing.leBounceSoundType = LEBS_BRASS;
  casing.leMarkType = LEMT_NONE;
  casing.bounceFactor = 0.4f;
  casing.startTime = cg.time - 1000;
  casing.endTime = cg.time + 500;
  casing.pos.trType = TR_STATIONARY;
  VectorSet(casing.pos.trBase, -40.0f, 0.0f, -24.0f);
  // and something that is neither
  localEntity_t& puff = *CG_SmokePuff(origin, vec3_origin, 20, 1, 1, 1, 1, 2000, cg.time - 1000, 0, 0, 0);

  CG_GibsShockwave(blast, up, WP_ROCKET_LAUNCHER);

  // the chest 60 from the blast: away from it and up, at half the push by its size, and it bleeds again
  CHECK(chest->pos.trType == TR_GRAVITY);
  CHECK(chest->pos.trTime == cg.time);
  {
    vec3_t way;
    VectorSubtract(chest->pos.trBase, blast, way);
    VectorNormalize(way);
    way[2] += 0.5f;
    VectorNormalize(way);
    const float speed = BLAST * (1.0f - 60.0f / 120.0f) * PIECE_SPEED[3];
    CHECK(chest->pos.trDelta[0] == Catch::Approx(way[0] * speed));
    CHECK(chest->pos.trDelta[1] == Catch::Approx(0.0f));
    CHECK(chest->pos.trDelta[2] == Catch::Approx(way[2] * speed));
  }
  CHECK(chest->endTime == cg.time + 4000);
  CHECK(chest->leBounceSoundType == LEBS_BLOOD);
  CHECK(chest->leMarkType == LEMT_BLOOD);
  CHECK((chest->leFlags & LEF_TUMBLE) != 0);

  // weaker to the edge of the reach
  CHECK(leg->pos.trType == TR_GRAVITY);
  CHECK(VectorLength(leg->pos.trDelta) < VectorLength(chest->pos.trDelta));

  // out of reach, or born just now
  CHECK(head->pos.trType == TR_STATIONARY);
  CHECK(young->pos.trType == TR_STATIONARY);

  // the casing is lighter: three halves of the push, at two thirds of the reach
  CHECK(casing.pos.trType == TR_GRAVITY);
  {
    vec3_t way;
    VectorSubtract(casing.pos.trBase, blast, way);
    VectorNormalize(way);
    way[2] += 0.5f;
    VectorNormalize(way);
    const float speed = BLAST * (1.0f - 40.0f / 120.0f) * 1.5f;
    CHECK(VectorLength(casing.pos.trDelta) == Catch::Approx(speed));
    CHECK(casing.pos.trDelta[0] < 0.0f);
    CHECK(casing.pos.trDelta[2] > 0.0f);
  }
  CHECK(casing.endTime == cg.time + 4000);
  CHECK(casing.leBounceSoundType == LEBS_BRASS);
  CHECK(casing.leMarkType == LEMT_NONE);

  // the puff is no piece
  CHECK(puff.leType == LE_MOVE_SCALE_FADE);
  CHECK(puff.pos.trDelta[0] == 0.0f);

  // behind a wall the blast does not reach
  World blocked;
  const auto hidden = blocked.burst(origin, still);
  for (localEntity_t* le : hidden)
  {
    le->startTime = cg.time - 1000;
    le->pos.trType = TR_STATIONARY;
    VectorSet(le->pos.trBase, 60.0f, 0.0f, -24.0f);
  }
  wall = true;
  CG_GibsShockwave(blast, up, WP_ROCKET_LAUNCHER);
  for (const localEntity_t* le : hidden)
  {
    CHECK(le->pos.trType == TR_STATIONARY);
  }

  // a blast too small to reach a body throws nothing either
  World plasma;
  const auto near = plasma.burst(origin, still);
  for (localEntity_t* le : near)
  {
    le->startTime = cg.time - 1000;
    le->pos.trType = TR_STATIONARY;
    VectorSet(le->pos.trBase, 10.0f, 0.0f, -24.0f);
  }
  CG_GibsShockwave(blast, up, WP_PLASMAGUN);
  for (const localEntity_t* le : near)
  {
    CHECK(le->pos.trType == TR_STATIONARY);
  }
}

TEST_CASE("The blood trail of a fast gib", "[cgame][cg_gibs]")
{
  const localEntity_t slow = []() { localEntity_t gib {}; gib.pos.trType = TR_GRAVITY; VectorSet(gib.pos.trDelta, 300.0f, 0.0f, 0.0f); return gib; }();
  const localEntity_t edge = []() { localEntity_t gib {}; gib.pos.trType = TR_GRAVITY; VectorSet(gib.pos.trDelta, 600.0f, 0.0f, 0.0f); return gib; }();
  const localEntity_t rocket = []() { localEntity_t gib {}; gib.pos.trType = TR_GRAVITY; VectorSet(gib.pos.trDelta, 1000.0f, 0.0f, 0.0f); return gib; }();
  const localEntity_t twice = []() { localEntity_t gib {}; gib.pos.trType = TR_GRAVITY; VectorSet(gib.pos.trDelta, 1200.0f, 0.0f, 0.0f); return gib; }();
  const localEntity_t pad = []() { localEntity_t gib {}; gib.pos.trType = TR_GRAVITY; VectorSet(gib.pos.trDelta, 2500.0f, 0.0f, 0.0f); return gib; }();

  // the stock rhythm up to 600 u/s, then more often, down to twice
  CHECK(CG_GibsBloodTrailStep(&slow) == 150);
  CHECK(CG_GibsBloodTrailStep(&edge) == 150);
  CHECK(CG_GibsBloodTrailStep(&rocket) == 90);
  CHECK(CG_GibsBloodTrailStep(&twice) == 75);
  CHECK(CG_GibsBloodTrailStep(&pad) == 75);
}

TEST_CASE("A blood puff leaves its gib with its speed", "[cgame][cg_gibs]")
{
  World w;
  const vec3_t at = {5000.0f, 0.0f, 5000.0f};
  const vec3_t launch = {600.0f, -200.0f, 800.0f};

  localEntity_t gib {};
  gib.pos.trType = TR_GRAVITY;
  gib.pos.trTime = 1000;
  VectorCopy(launch, gib.pos.trDelta);

  localEntity_t* puff = CG_SmokePuff(at, vec3_origin, 20, 1, 1, 1, 1, 2000, 1100, 0, 0, 0);
  CG_GibsBloodPuff(puff, &gib, 1100);

  CHECK(puff->leType == LE_BLOOD_PUFF);
  // at 1100 the gib flies at (600, -200, 720): gravity took 80 from the climb in 100 ms.
  // The whole way of the puff is that speed over half of GIBS_BLOOD_STOP.
  CHECK(puff->pos.trDelta[0] == Catch::Approx(45.0f));
  CHECK(puff->pos.trDelta[1] == Catch::Approx(-15.0f));
  CHECK(puff->pos.trDelta[2] == Catch::Approx(54.0f));
  CHECK(puff->startTime == 1100);

  // a gib at rest leaves the stock puff
  localEntity_t resting {};
  resting.pos.trType = TR_STATIONARY;
  localEntity_t* still = CG_SmokePuff(at, vec3_origin, 20, 1, 1, 1, 1, 2000, 1100, 0, 0, 0);
  CG_GibsBloodPuff(still, &resting, 1100);
  CHECK(still->leType == LE_FALL_SCALE_FADE);
  CHECK(still->pos.trDelta[0] == 0.0f);
  CHECK(still->pos.trDelta[1] == 0.0f);
  CHECK(still->pos.trDelta[2] == 40.0f);
}

TEST_CASE("The air stops a blood puff", "[cgame][cg_gibs]")
{
  World w;
  const vec3_t at = {5000.0f, 0.0f, 5000.0f};
  const int t0 = 2000;

  localEntity_t* puff = CG_SmokePuff(at, vec3_origin, 20, 1, 1, 1, 1, 2000, t0, 0, 0, 0);
  puff->leType = LE_BLOOD_PUFF;
  VectorSet(puff->pos.trDelta, 300.0f, 0.0f, 0.0f);

  // evenly to a stop in GIBS_BLOOD_STOP = 150 ms
  struct
  {
    int age;
    float gone;
  } const ages[] = {
    {-5, 0.0f},
    {0, 0.0f},
    {75, 0.75f},
    {150, 1.0f},
    {1000, 1.0f}
  };
  for (const auto& a : ages)
  {
    cg.time = t0 + a.age;
    added.clear();
    CG_AddBloodPuff(puff);
    REQUIRE(added.size() == 1);
    CHECK(added[0].origin[0] == Catch::Approx(5000.0f + 300.0f * a.gone));
    CHECK(added[0].origin[1] == 0.0f);
    // it settles 40 units over its life, as the stock puff
    CHECK(added[0].origin[2] == Catch::Approx(5000.0f - 40.0f * a.age / 2000.0f));
    CHECK(isFinite(added[0].origin));
  }
}

TEST_CASE("The blood of a gib stays behind it", "[cgame][cg_gibs]")
{
  World w;
  const vec3_t at = {5000.0f, 5000.0f, 5000.0f};
  const float speed = 2000.0f;
  const vec3_t launch = {speed, 0.0f, 0.0f};

  localEntity_t gib {};
  gib.pos.trType = TR_GRAVITY;
  gib.pos.trTime = 1000;
  VectorCopy(launch, gib.pos.trDelta);

  localEntity_t* puff = CG_SmokePuff(at, vec3_origin, 20, 1, 1, 1, 1, 2000, 1000, 0, 0, 0);
  CG_GibsBloodPuff(puff, &gib, 1000);

  for (int age = 0; age <= 400; age += 10)
  {
    cg.time = 1000 + age;
    added.clear();
    CG_AddBloodPuff(puff);
    REQUIRE(added.size() == 1);
    // the gib (no gravity along x) is this far along; the puff came off it at 5000
    const float gibX = at[0] + speed * age / 1000.0f;
    const float puffX = added[0].origin[0];
    CHECK(puffX >= at[0]);
    CHECK(puffX <= gibX);
  }
}

TEST_CASE("The stain grows with the force of the impact", "[cgame][cg_gibs]")
{
  World w;
  const vec3_t floorNormal = {0.0f, 0.0f, 1.0f};
  localEntity_t piece {};

  // the stock stain at 500 u/s into the floor: 16..47
  piece.leMarkType = LEMT_BLOOD;
  stain(piece, vec3_t {0.0f, 0.0f, -500.0f}, floorNormal);
  REQUIRE(stains.size() == 1);
  CHECK(stains[0].radius >= 16.0f - EDGE);
  CHECK(stains[0].radius <= 47.0f + EDGE);
  CHECK(stains[0].center[0] == Catch::Approx(1000.0f));
  CHECK(stains[0].center[1] == Catch::Approx(1000.0f));
  CHECK(stains[0].center[2] == Catch::Approx(1000.0f));
  // hard enough to stain again where it lands next
  CHECK(piece.leMarkType == LEMT_BLOOD);

  // 0.6 of the way at 100 u/s into it, and the piece is through staining
  piece.leMarkType = LEMT_BLOOD;
  stain(piece, vec3_t {0.0f, 0.0f, -100.0f}, floorNormal);
  REQUIRE(stains.size() == 1);
  CHECK(stains[0].radius >= 16.0f * 0.6f - EDGE);
  CHECK(stains[0].radius <= 47.0f * 0.6f + EDGE);
  CHECK(piece.leMarkType == LEMT_NONE);

  // a grazing piece only touches the floor, however fast it slides: 100 into it
  piece.leMarkType = LEMT_BLOOD;
  stain(piece, vec3_t {1000.0f, 0.0f, -100.0f}, floorNormal);
  REQUIRE(stains.size() == 1);
  CHECK(stains[0].radius >= 16.0f * 0.6f - EDGE);
  CHECK(stains[0].radius <= 47.0f * 0.6f + EDGE);

  // a hard hit: the stain at its most, and the blood flies out of it
  piece.leMarkType = LEMT_BLOOD;
  stain(piece, vec3_t {0.0f, 0.0f, -1500.0f}, floorNormal);
  REQUIRE(stains.size() == 5);
  CHECK(stains[0].radius >= 16.0f * 1.6f - EDGE);
  CHECK(stains[0].radius <= 47.0f * 1.6f + EDGE);
  for (size_t i = 1; i < stains.size(); i++)
  {
    CHECK(stains[i].radius >= 4.0f - EDGE);
    CHECK(stains[i].radius <= 13.0f + EDGE);
    // a droplet lies in the floor, next to the stain
    CHECK(stains[i].center[2] == Catch::Approx(1000.0f));
    const float away = std::hypot(stains[i].center[0] - 1000.0f, stains[i].center[1] - 1000.0f);
    CHECK(away >= 38.0f - EDGE);
    CHECK(away <= 95.0f + EDGE);
  }
  CHECK(piece.leMarkType == LEMT_BLOOD);
}

TEST_CASE("The blood of a hard hit flies downhill and where the piece slides", "[cgame][cg_gibs]")
{
  World w;
  localEntity_t piece {};
  piece.leMarkType = LEMT_BLOOD;

  // into a wall at 1200 u/s: three droplets, in the wall, and the ones that point down fly farther
  double down = 0.0, up = 0.0, sideways = 0.0;
  int downDroplets = 0, upDroplets = 0, sidewaysDroplets = 0;
  const vec3_t wallNormal = {1.0f, 0.0f, 0.0f};
  for (int i = 0; i < 400; i++)
  {
    piece.leMarkType = LEMT_BLOOD;
    stain(piece, vec3_t {-1200.0f, 0.0f, 0.0f}, wallNormal);
    REQUIRE(stains.size() == 4);
    for (size_t k = 1; k < stains.size(); k++)
    {
      // in the wall
      CHECK(stains[k].center[0] == Catch::Approx(1000.0f));
      const float dy = stains[k].center[1] - 1000.0f;
      const float dz = stains[k].center[2] - 1000.0f;
      const float away = std::hypot(dy, dz);
      if (dz < -1.0f)
      {
        down += away;
        downDroplets++;
      }
      else if (dz > 1.0f)
      {
        up += away;
        upDroplets++;
      }
      sideways += std::fabs(dy);
    }
  }
  REQUIRE(downDroplets > 400);
  REQUIRE(upDroplets > 400);
  // the stretch downhill is up to half of the way: a good third farther down than up
  CHECK(down / downDroplets > up / upDroplets * 1.25);
  // and it is downhill, not any way across the wall: the mean way sideways is the one without a stretch
  CHECK(sideways / 1200 < 44.0);
  CHECK(sideways / 1200 > 36.0);

  // along the floor at 1000 u/s, sliding to +x: two droplets, and the ones ahead of the piece fly farther
  double ahead = 0.0, behind = 0.0;
  int aheadDroplets = 0, behindDroplets = 0;
  const vec3_t floorNormal = {0.0f, 0.0f, 1.0f};
  for (int i = 0; i < 400; i++)
  {
    piece.leMarkType = LEMT_BLOOD;
    stain(piece, vec3_t {500.0f, 0.0f, -1000.0f}, floorNormal);
    REQUIRE(stains.size() == 3);
    for (size_t k = 1; k < stains.size(); k++)
    {
      // in the floor
      CHECK(stains[k].center[2] == Catch::Approx(1000.0f));
      const float dx = stains[k].center[0] - 1000.0f;
      const float dy = stains[k].center[1] - 1000.0f;
      const float away = std::hypot(dx, dy);
      if (dx > 1.0f)
      {
        ahead += away;
        aheadDroplets++;
      }
      else if (dx < -1.0f)
      {
        behind += away;
        behindDroplets++;
      }
    }
  }
  REQUIRE(aheadDroplets > 250);
  REQUIRE(behindDroplets > 150);
  // the stretch along the slide is up to four fifths of the way
  CHECK(ahead / aheadDroplets > behind / behindDroplets * 1.35);
}

TEST_CASE("More gibs and blood leaves four stains at every bounce", "[cgame][cg_gibs]")
{
  World w;
  const vec3_t floorNormal = {0.0f, 0.0f, 1.0f};
  localEntity_t piece {};
  piece.leMarkType = LEMT_BLOOD;

  cg_gibs.integer = 2;
  stain(piece, vec3_t {0.0f, 0.0f, -100.0f}, floorNormal);
  REQUIRE(stains.size() == 4);
  // twice the stain of cg_gibs 1: 0.6 of the way at 100 u/s
  CHECK(stains[0].radius >= 16.0f * 1.2f - EDGE);
  CHECK(stains[0].radius <= 47.0f * 1.2f + EDGE);
  for (size_t k = 1; k < stains.size(); k++)
  {
    CHECK(stains[k].radius >= 8.0f - EDGE);
    CHECK(stains[k].radius <= 26.0f + EDGE);
  }

  // everything that is not the blood of a gib is the stock mark
  piece.leMarkType = LEMT_BURN;
  stain(piece, vec3_t {0.0f, 0.0f, -1500.0f}, floorNormal);
  REQUIRE(stains.size() == 1);
  CHECK(stains[0].radius >= 8.0f - EDGE);
  CHECK(stains[0].radius <= 23.0f + EDGE);
  CHECK(piece.leMarkType == LEMT_NONE);

  // the ice of a frozen body
  piece.leMarkType = LEMT_BLOOD;
  piece.refEntity.customShader = cgs.media.freezeShader;
  stain(piece, vec3_t {0.0f, 0.0f, -1500.0f}, floorNormal);
  REQUIRE(stains.size() == 4);
  CHECK(piece.leMarkType == LEMT_NONE);
}

TEST_CASE("A rail through a body knocks blood out of it", "[cgame][cg_gibs]")
{
  World w;
  Keep keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  // along x, 10 to the side of the body: in at its left side, out of its right
  vec3_t from = {-500.0f, 10.0f, 0.0f};
  vec3_t to = {500.0f, 10.0f, 0.0f};
  const vec3_t into = {-15.0f, 10.0f, 0.0f};
  const vec3_t out = {15.0f, 10.0f, 0.0f};
  // a hit for 100 kicks the body at 500 u/s, and the blood leaves 500 faster
  const float LENGTH = (500.0f + 500.0f) * 250.0f / 2000.0f;

  w.player(3, still);
  CG_GibsRailBlood(from, to, 9);
  const RailBlood blood = railBlood();

  // where the beam went in: the hit, as every hit is drawn
  REQUIRE(blood.hits == 1);
  localEntity_t* hit = ofType(LE_EXPLOSION)[0];
  CHECK(hit->startTime == 20000);
  CHECK(hit->refEntity.reType == RT_SPRITE);
  CHECK(hit->refEntity.origin[0] == Catch::Approx(into[0]));
  CHECK(hit->refEntity.origin[1] == Catch::Approx(into[1]));
  CHECK(hit->refEntity.origin[2] == Catch::Approx(into[2]));

  // out of the far side: a thin stream of 26 drops, every one from the place the beam came out, and on along the beam
  REQUIRE(blood.jet.size() == 26);
  localEntity_t* head = nullptr;
  localEntity_t* tail = nullptr;
  int stains = 0;
  for (const localEntity_t* le : blood.jet)
  {
    CHECK(le->leType == LE_BLOOD_JET);
    CHECK(le->pos.trBase[0] == Catch::Approx(out[0]));
    CHECK(le->pos.trBase[1] == Catch::Approx(out[1]));
    CHECK(le->pos.trBase[2] == Catch::Approx(out[2]));
    const float along = le->pos.trDelta[0];
    const float aside = std::hypot(le->pos.trDelta[1], le->pos.trDelta[2]);
    CHECK(along > 0.0f);
    // a thin stream: never more than a third of its way aside
    CHECK(aside <= 0.35f * along + 0.5f);
    // it flies a little way: from near two fifths of the way of the first drop to one and a half of it
    CHECK(along >= LENGTH * 0.4f);
    CHECK(along <= LENGTH * 1.5f + 0.5f);
    // small
    CHECK(le->refEntity.radius >= 1.4f);
    CHECK(le->refEntity.radius <= 3.8f);
    // it leaves within 70 ms, and lives two seconds at the most
    CHECK(le->startTime >= 20000);
    CHECK(le->startTime <= 20070);
    CHECK(le->endTime == le->startTime + 2000);
    // every third leaves a stain
    if (le->leMarkType == LEMT_BLOOD)
    {
      stains++;
    }
    else
    {
      CHECK(le->leMarkType == LEMT_NONE);
    }
    // told from the drops ahead by its size: those are smaller
    if (le->startTime == 20000 && le->refEntity.radius >= 3.4f && (!head || le->pos.trDelta[0] > head->pos.trDelta[0]))
    {
      head = const_cast<localEntity_t*>(le);
    }
    if (le->startTime == 20070 && le->refEntity.radius <= 2.4f && (!tail || le->pos.trDelta[0] < tail->pos.trDelta[0]))
    {
      tail = const_cast<localEntity_t*>(le);
    }
  }
  CHECK(stains == 9);
  // the first drop out flies farthest, the last one, 70 ms later, about half as far
  REQUIRE(head != nullptr);
  REQUIRE(tail != nullptr);
  // (the way aside takes a hundredth or two off the way along)
  CHECK(head->pos.trDelta[0] >= LENGTH * 0.85f * 0.97f);
  CHECK(head->pos.trDelta[0] <= LENGTH * 1.15f);
  CHECK(tail->pos.trDelta[0] >= LENGTH * 0.4f);
  CHECK(tail->pos.trDelta[0] <= LENGTH * 0.6f);
  // and thins out towards the wound
  CHECK(head->refEntity.radius >= 3.4f);
  CHECK(tail->refEntity.radius <= 2.4f);
}

TEST_CASE("The stream flies a little way and comes down", "[cgame][cg_gibs]")
{
  World w;
  // one drop by hand: it leaves at once and has 50 units of way along x
  const auto make = []() {
    CG_InitLocalEntities();
    localEntity_t* le = CG_AllocLocalEntity();
    le->leType = LE_BLOOD_JET;
    le->startTime = 20000;
    le->endTime = 22000;
    le->leMarkType = LEMT_BLOOD;
    VectorSet(le->pos.trBase, 15.0f, 10.0f, 0.0f);
    VectorSet(le->pos.trDelta, 50.0f, 0.0f, 0.0f);
    VectorSet(le->color, 1.0f, 0.0f, 0.0f);
    le->color[3] = 1.0f;
    le->radius = 3.0f;
    le->refEntity.reType = RT_SPRITE;
    le->refEntity.radius = 3.0f;
    VectorCopy(le->pos.trBase, le->refEntity.origin);
    return le;
  };
  const auto place = [](const localEntity_t* le) {
    added.clear();
    CG_AddBloodJet(const_cast<localEntity_t*>(le));
    return added.size();
  };

  localEntity_t* drop = make();
  // not its time yet
  cg.time = 19990;
  CHECK(place(drop) == 0);

  // just out of the wound
  cg.time = 20000;
  REQUIRE(place(drop) == 1);
  CHECK(added[0].origin[0] == Catch::Approx(15.0f));
  CHECK(added[0].origin[1] == Catch::Approx(10.0f));
  CHECK(added[0].origin[2] == Catch::Approx(0.0f));

  // halfway through the time the air takes its speed: three quarters of the way, and 6 down
  cg.time = 20125;
  REQUIRE(place(drop) == 1);
  CHECK(added[0].origin[0] == Catch::Approx(15.0f + 37.5f));
  CHECK(added[0].origin[1] == Catch::Approx(10.0f));
  CHECK(added[0].origin[2] == Catch::Approx(-6.25f));

  // the air has its speed: the whole way, 25 down
  cg.time = 20250;
  REQUIRE(place(drop) == 1);
  CHECK(added[0].origin[0] == Catch::Approx(65.0f));
  CHECK(added[0].origin[2] == Catch::Approx(-25.0f));

  // and then it only falls, like every piece
  cg.time = 21250;
  REQUIRE(place(drop) == 1);
  CHECK(added[0].origin[0] == Catch::Approx(65.0f));
  CHECK(added[0].origin[2] == Catch::Approx(-625.0f));

  // the ground: there it ends, with its stain
  drop = make();
  wall = true;
  cg.time = 20000;
  stains.clear();
  CHECK(place(drop) == 0);
  CHECK(stains.size() == 1);
  CHECK(stains[0].radius >= 3.0f - EDGE);
  CHECK(stains[0].radius <= 7.0f + EDGE);

  // a drop that was to leave no stain leaves none
  drop = make();
  drop->leMarkType = LEMT_NONE;
  stains.clear();
  CHECK(place(drop) == 0);
  CHECK(stains.empty());
}

TEST_CASE("A rail that misses a body knocks nothing out of it", "[cgame][cg_gibs]")
{
  World w;
  Keep keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};

  w.player(3, still);
  // 15 past the body and 25 more: too far beside it
  vec3_t beside = {-500.0f, 40.0f, 4.0f};
  vec3_t besideTo = {500.0f, 40.0f, 4.0f};
  CG_GibsRailBlood(beside, besideTo, 9);
  CHECK(railBlood().hits == 0);
  CHECK(railBlood().jet.empty());

  // 13 past the body: it counts, for the server hit the body where it was when the shooter fired.
  // In where the beam passes closest, out a body's width further on.
  vec3_t near = {-500.0f, 28.0f, 4.0f};
  vec3_t nearTo = {500.0f, 28.0f, 4.0f};
  CG_GibsRailBlood(near, nearTo, 9);
  const RailBlood blood = railBlood();
  REQUIRE(blood.hits == 1);
  REQUIRE(blood.jet.size() == 26);
  for (const localEntity_t* le : blood.jet)
  {
    CHECK(le->pos.trBase[0] == Catch::Approx(30.0f));
    CHECK(le->pos.trBase[1] == Catch::Approx(28.0f));
    CHECK(le->pos.trBase[2] == Catch::Approx(4.0f));
  }
  localEntity_t* hit = ofType(LE_EXPLOSION)[0];
  CHECK(hit->refEntity.origin[0] == Catch::Approx(0.0f));
  CHECK(hit->refEntity.origin[1] == Catch::Approx(28.0f));

  // nobody there: nothing
  World empty;
  vec3_t from = {-500.0f, 10.0f, 0.0f};
  vec3_t to = {500.0f, 10.0f, 0.0f};
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 0);
  CHECK(railBlood().jet.empty());
}

TEST_CASE("A rail knocks blood only out of those the shot hurts", "[cgame][cg_gibs]")
{
  World w;
  Keep keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  vec3_t from = {-500.0f, 0.0f, 0.0f};
  vec3_t to = {500.0f, 0.0f, 0.0f};

  // the shooter stands in his own beam: nothing out of him
  w.player(9, still);
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 0);
  CHECK(railBlood().jet.empty());

  // a body that is no player entity any more: torn apart by this beam, its pieces carry the blood
  entityState_t& torn = w.player(3, still);
  torn.eType = ET_INVISIBLE;
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 0);

  // a corpse
  entityState_t& dead = w.player(4, still);
  dead.eFlags = EF_DEAD;
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 0);

  // in a team game a teammate of the shooter is not hit; the other team is
  cgs.gametype = GT_TEAM;
  cgs.clientinfo[9].team = TEAM_RED;
  entityState_t& mate = w.player(5, still);
  mate.clientNum = 5;
  cgs.clientinfo[5].team = TEAM_RED;
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 0);
  CHECK(railBlood().jet.empty());

  entityState_t& foe = w.player(6, still);
  foe.clientNum = 6;
  cgs.clientinfo[6].team = TEAM_BLUE;
  CG_GibsRailBlood(from, to, 9);
  CHECK(railBlood().hits == 1);
  REQUIRE(railBlood().jet.size() == 26);
}

TEST_CASE("A rail knocks blood out of a crouched body where its box is", "[cgame][cg_gibs]")
{
  World w;
  Keep keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  // through 20 above the origin: the chest of a standing body, above a crouched one
  vec3_t from = {-500.0f, 0.0f, 20.0f};
  vec3_t to = {500.0f, 0.0f, 20.0f};

  entityState_t& body = w.player(3, still, LEGS_IDLECR);
  CG_GibsRailBlood(from, to, 9);
  const RailBlood blood = railBlood();
  REQUIRE(blood.jet.size() == 26);
  // above the box of the crouched body: in where the beam passes closest, out a body's width on
  localEntity_t* drop = blood.jet[0];
  CHECK(drop->pos.trBase[0] == Catch::Approx(30.0f));
  CHECK(drop->pos.trBase[2] == Catch::Approx(20.0f));

  body.legsAnim = LEGS_IDLE;
  CG_InitLocalEntities();
  CG_GibsRailBlood(from, to, 9);
  const RailBlood standing = railBlood();
  REQUIRE(standing.jet.size() == 26);
  // through the box of the standing body
  CHECK(standing.jet[0]->pos.trBase[0] == Catch::Approx(15.0f));
  CHECK(standing.jet[0]->pos.trBase[2] == Catch::Approx(20.0f));
}

TEST_CASE("The blood of a body our own predicted rail went through", "[cgame][cg_gibs]")
{
  World w;
  Keep keep;
  // the body is where it is drawn
  VectorSet(cg_entities[3].lerpOrigin, 0.0f, 100.0f, 0.0f);
  cg_entities[3].currentState.legsAnim = LEGS_IDLE;

  vec3_t from = {-500.0f, 100.0f, 0.0f};
  vec3_t to = {500.0f, 100.0f, 0.0f};
  CG_GibsRailHit(from, to, 3);
  const RailBlood blood = railBlood();
  REQUIRE(blood.hits == 1);
  REQUIRE(blood.jet.size() == 26);
  for (const localEntity_t* le : blood.jet)
  {
    CHECK(le->pos.trBase[0] == Catch::Approx(15.0f));
    CHECK(le->pos.trBase[1] == Catch::Approx(100.0f));
  }
  localEntity_t* hit = ofType(LE_EXPLOSION)[0];
  CHECK(hit->refEntity.origin[0] == Catch::Approx(-15.0f));
  CHECK(hit->refEntity.origin[1] == Catch::Approx(100.0f));

  // a number that is no player
  CG_InitLocalEntities();
  CG_GibsRailHit(from, to, MAX_CLIENTS + 4);
  CHECK(railBlood().hits == 0);
  CHECK(railBlood().jet.empty());
}

TEST_CASE("A hit of any weapon but the rail drips blood from the wound", "[cgame][cg_gibs]")
{
  World w;
  KeepBodies keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  // the hit on the left side of the body
  const vec3_t point = {-15.0f, 10.0f, 0.0f};
  struct
  {
    int weapon;
    int drops;
  } const hits[] = {
    {WP_MACHINEGUN, 2},
    {WP_SHOTGUN, 2},
    {WP_LIGHTNING, 2},
    {WP_PLASMAGUN, 3},
    {WP_ROCKET_LAUNCHER, 6},
    {WP_GRENADE_LAUNCHER, 6},
    {WP_BFG, 6}
  };

  for (const auto& hit : hits)
  {
    CAPTURE(hit.weapon);
    CG_InitLocalEntities();
    body(3, still);
    CG_GibsHitBlood(point, 3, hit.weapon);
    const auto drip = ofType(LE_BLOOD_JET);
    REQUIRE((int)drip.size() == hit.drops);

    std::vector<int> starts;
    for (const localEntity_t* le : drip)
    {
      starts.push_back(le->startTime);
      // out of the wound: about the place of the hit
      CHECK(std::fabs(le->pos.trBase[0] - point[0]) <= 2.0f + EDGE);
      CHECK(std::fabs(le->pos.trBase[1] - point[1]) <= 2.0f + EDGE);
      CHECK(std::fabs(le->pos.trBase[2] - point[2]) <= 1.5f + EDGE);
      // it does not fly: aside by 3 units at the most, up or down by one, then it only falls
      CHECK(std::fabs(le->pos.trDelta[0]) <= 3.0f + EDGE);
      CHECK(std::fabs(le->pos.trDelta[1]) <= 3.0f + EDGE);
      CHECK(std::fabs(le->pos.trDelta[2]) <= 1.0f + EDGE);
      CHECK(le->refEntity.radius >= 1.6f);
      CHECK(le->refEntity.radius <= 2.2f + EDGE);
      CHECK(le->endTime == le->startTime + 2000);
      // every drop leaves its stain on the ground
      CHECK(le->leMarkType == LEMT_BLOOD);
    }
    // in drops, one after another
    std::sort(starts.begin(), starts.end());
    for (size_t i = 0; i < starts.size(); i++)
    {
      CHECK(starts[i] == 20000 + 45 * (int)i);
    }
  }
}

TEST_CASE("Nothing drips out of what is no living player hit by a weapon", "[cgame][cg_gibs]")
{
  World w;
  KeepBodies keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  const vec3_t point = {-15.0f, 10.0f, 0.0f};
  // the rail has the stream out of the far side instead, and the gauntlet and the grapple are no shots
  // that knock blood out
  const int noBlood[] = {WP_NONE, WP_GAUNTLET, WP_GRAPPLING_HOOK, WP_RAILGUN, WP_NUM_WEAPONS};

  body(3, still);
  for (const int weapon : noBlood)
  {
    CG_GibsHitBlood(point, 3, weapon);
  }
  CHECK(ofType(LE_BLOOD_JET).empty());
  // a number that is no player
  CG_GibsHitBlood(point, MAX_CLIENTS + 4, WP_PLASMAGUN);
  CG_GibsHitBlood(point, -1, WP_PLASMAGUN);
  CHECK(ofType(LE_BLOOD_JET).empty());
  // the body of the viewer (client 0 here): not in the snapshot, the screen has its own blood
  CG_GibsHitBlood(point, 0, WP_PLASMAGUN);
  CHECK(ofType(LE_BLOOD_JET).empty());
  // a body the client does not have now
  cg_entities[3].currentValid = qfalse;
  CG_GibsHitBlood(point, 3, WP_PLASMAGUN);
  CHECK(ofType(LE_BLOOD_JET).empty());
  // a corpse, and a body that is no player entity any more (torn apart: its pieces carry the blood)
  body(3, still);
  cg_entities[3].currentState.eFlags = EF_DEAD;
  CG_GibsHitBlood(point, 3, WP_PLASMAGUN);
  CHECK(ofType(LE_BLOOD_JET).empty());
  body(3, still);
  cg_entities[3].currentState.eType = ET_INVISIBLE;
  CG_GibsHitBlood(point, 3, WP_PLASMAGUN);
  CHECK(ofType(LE_BLOOD_JET).empty());
}

TEST_CASE("A drop of a hit falls to the floor and leaves its stain", "[cgame][cg_gibs]")
{
  World w;
  KeepBodies keep;
  const vec3_t still = {0.0f, 0.0f, 0.0f};
  // a hit 24 above the origin of the body: 48 above the ground
  const vec3_t point = {-15.0f, 0.0f, 24.0f};

  body(3, still);
  CG_GibsHitBlood(point, 3, WP_LIGHTNING);
  const auto drip = ofType(LE_BLOOD_JET);
  REQUIRE(drip.size() == 2);
  localEntity_t* first = drip[0]->startTime <= drip[1]->startTime ? drip[0] : drip[1];
  localEntity_t* second = first == drip[0] ? drip[1] : drip[0];
  CHECK(first->startTime == 20000);
  CHECK(second->startTime == 20045);

  localEntity_t* order[2] = {first, second};

  // the first is on its way while the second is still in the wound
  cg.time = 20020;
  added.clear();
  for (localEntity_t* le : order)
  {
    CG_AddBloodJet(le);
  }
  REQUIRE(added.size() == 1);
  CHECK(std::fabs(added[0].origin[0] - point[0]) <= 2.0f + 3.0f + EDGE);
  CHECK(std::fabs(added[0].origin[2] - point[2]) <= 2.6f);

  // both: 100 ms after the hit the first is 4 down, the second, 55 ms out, 1 down
  cg.time = 20100;
  added.clear();
  for (localEntity_t* le : order)
  {
    CG_AddBloodJet(le);
  }
  REQUIRE(added.size() == 2);
  CHECK(std::fabs(added[0].origin[2] - (point[2] - 4.0f)) <= 2.6f);
  CHECK(std::fabs(added[1].origin[2] - (point[2] - 1.2f)) <= 2.6f);

  // at 245 ms the first is 24 down, the second 16
  cg.time = 20245;
  added.clear();
  for (localEntity_t* le : order)
  {
    CG_AddBloodJet(le);
  }
  REQUIRE(added.size() == 2);
  CHECK(std::fabs(added[0].origin[2] - (point[2] - 24.0f)) <= 2.6f);
  CHECK(std::fabs(added[1].origin[2] - (point[2] - 16.0f)) <= 2.6f);

  // the ground under them: there they end, each with a stain about its size again
  cg.time = 20300;
  wall = true;
  stains.clear();
  for (localEntity_t* le : order)
  {
    CG_AddBloodJet(le);
  }
  CHECK(stains.size() == 2);
  for (const Stain& s : stains)
  {
    CHECK(s.radius >= 1.6f * 1.5f + 0.5f - EDGE);
    CHECK(s.radius <= 2.2f * 1.5f + 0.5f + 1.5f + EDGE);
  }
}

TEST_CASE("Gibs and blood with any numbers", "[cgame][cg_gibs]")
{
  World w;
  std::mt19937 rng(20261206);
  std::uniform_real_distribution<float> coord(-3000.0f, 3000.0f);

  cg.time = 1000;
  for (int i = 0; i < 2000; i++)
  {
    vec3_t origin, server, speed, flight, at;
    for (int k = 0; k < 3; k++)
    {
      origin[k] = coord(rng);
      server[k] = coord(rng);
      speed[k] = coord(rng);
      flight[k] = coord(rng);
      at[k] = coord(rng);
    }

    w.now->numEntities = 0;
    w.bodyFlew(speed);
    // every kind of hit at once: the body is torn apart by one of them, or by none
    w.blast((i & 1) ? EV_MISSILE_HIT : EV_MISSILE_MISS, (i % 3) ? WP_ROCKET_LAUNCHER : WP_GRENADE_LAUNCHER, at, flight, (i % 2) ? BODY : 0);
    w.rail(flight, origin);

    const auto gibs = w.burst(origin, server);
    for (const localEntity_t* le : gibs)
    {
      CHECK(isFinite(le->pos.trDelta));
      CHECK(isFinite(le->pos.trBase));
      CHECK(isFinite(le->angles.trDelta));
      CHECK(isFinite(le->angles.trBase));
      // the place of every piece is inside the box of the body
      CHECK(le->pos.trBase[2] >= origin[2] - 24.0f - EDGE);
      CHECK(le->pos.trBase[2] <= origin[2] + 32.0f + EDGE);
    }

    // a blast right there: what it does is finite too (the pieces of just now are its own burst)
    CG_GibsShockwave(origin, flight, (i % 2) ? WP_ROCKET_LAUNCHER : WP_PLASMAGUN);
    for (const localEntity_t* le : gibs)
    {
      CHECK(isFinite(le->pos.trDelta));
      CHECK(isFinite(le->pos.trBase));
      CHECK(isFinite(le->angles.trDelta));
    }

    vec3_t away;
    for (int k = 0; k < 3; k++)
    {
      away[k] = 5000.0f + coord(rng);
    }
    localEntity_t* puff = CG_SmokePuff(away, vec3_origin, 20, 1, 1, 1, 1, 2000, 1100, 0, 0, 0);
    localEntity_t gib {};
    gib.pos.trType = TR_GRAVITY;
    gib.pos.trTime = 1000;
    VectorCopy(speed, gib.pos.trDelta);
    const int step = CG_GibsBloodTrailStep(&gib);
    CHECK(step >= 75);
    CHECK(step <= 150);
    CG_GibsBloodPuff(puff, &gib, 1100);
    CHECK(isFinite(puff->pos.trDelta));
    added.clear();
    // any moment of its life: the stock puffs are freed at the end of it
    cg.time = 1100 + static_cast<int>(fabsf(coord(rng))) % 1999;
    CG_AddBloodPuff(puff);
    CHECK(added.size() == 1);
    CHECK(isFinite(added[0].origin));

    // a stain at any speed into any surface
    trace_t trace {};
    trace.fraction = 0.0f;
    VectorCopy(away, trace.endpos);
    VectorCopy(flight, trace.plane.normal);
    VectorNormalize(trace.plane.normal);
    gib.leMarkType = LEMT_BLOOD;
    // every fifth piece was born inside something
    trace.allsolid = (i % 5 == 0) ? qtrue : qfalse;
    trace.startsolid = trace.allsolid;
    stains.clear();
    CG_GibsBounceMark(&gib, &trace);
    CHECK(stains.size() >= 1);
    CHECK(stains.size() <= 9);
    for (const Stain& s : stains)
    {
      CHECK(isFinite(s.center));
      CHECK(s.radius >= 4.0f - EDGE);
    }
  }
}
