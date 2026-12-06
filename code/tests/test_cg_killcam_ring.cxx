#include <catch2/catch_test_macros.hpp>
#include <cgame/cg_local.h>

/* Busy and quiet moments in turn: the laps of the killcam ring end at different places */
static int KillcamRingTestEntities(int step)
{
  return ((step / 50) % 2) ? 20 : 60;
}

static int KillcamRingTestTime(int step)
{
  return 1000 + step * 8;
}

TEST_CASE("Test cg_killcam: the ring hands back the snapshots it stored", "[cgame][cg_killcam]")
{
  static snapshot_t in;
  static snapshot_t out;
  const int steps = 3000;
  const int lag = 700;   /* the replay reads the history some seconds behind the live game */
  int step, i;
  int reads = 0, wrong = 0, firstWrong = -1;

  cg.demoPlayback = qfalse;
  CG_KillcamMapRestart();

  for (step = 0; step < steps; step++)
  {
    memset(&in, 0, sizeof(in));
    in.serverTime = KillcamRingTestTime(step);
    in.serverCommandSequence = step;
    in.numEntities = KillcamRingTestEntities(step);
    for (i = 0; i < in.numEntities; i++)
    {
      in.entities[i].number = i;
      in.entities[i].time = in.serverTime;
    }
    CG_KillcamRecordSnapshot(&in);

    if (step >= lag && CG_KillcamReadRing(&out))
    {
      /* serverCommandSequence comes from the record, everything else from the ring bytes */
      const int stored = out.serverCommandSequence;
      const int time = KillcamRingTestTime(stored);
      const bool intact = out.serverTime == time &&
                          out.numEntities == KillcamRingTestEntities(stored) &&
                          out.entities[out.numEntities - 1].number == out.numEntities - 1 &&
                          out.entities[out.numEntities - 1].time == time;

      reads++;
      if (!intact)
      {
        if (firstWrong < 0)
        {
          firstWrong = stored;
        }
        wrong++;
      }
    }
  }

  CG_KillcamMapRestart();

  INFO("records read: " << reads << ", overwritten ones among them: " << wrong << ", the first: " << firstWrong);
  CHECK(reads > 0);
  CHECK(wrong == 0);
}
