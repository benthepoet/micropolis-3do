/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Unit test for mps.c: good and bad scripts, the chain and SHA-256.
 * Every rule in docs/SCRIPT_FORMAT.md that the parser enforces has a
 * failing case here.
 */
#include <stdio.h>
#include <string.h>
#include "mps.h"

static int failures = 0;

#define HDR "micropolis-script 1\nname t\nstart generate 1\nseed 1\n" \
  "frames 100\npriority 2\nspeed 3\noption autobudget 1\n" \
  "option autogoto 0\noption autobulldoze 1\noption disasters 0\n" \
  "option sound 0\noption animation 1\noption messages 1\n" \
  "option notices 1\n"

static void good(const char *what, const char *text, long nev)
{
  MpsScript s;
  if (mps_parse(text, (long)strlen(text), &s) != 0) {
    printf("FAIL %s: rejected: %s\n", what, s.err);
    failures++;
    return;
  }
  if (s.nev != nev) {
    printf("FAIL %s: %ld events, want %ld\n", what, s.nev, nev);
    failures++;
  }
  mps_free(&s);
}

static void bad(const char *what, const char *text, const char *want)
{
  MpsScript s;
  if (mps_parse(text, (long)strlen(text), &s) == 0) {
    printf("FAIL %s: accepted\n", what);
    failures++;
    mps_free(&s);
    return;
  }
  if (strstr(s.err, want) == NULL) {
    printf("FAIL %s: error \"%s\", want \"%s\"\n", what, s.err, want);
    failures++;
  }
}

int main(void)
{
  MpsScript s;
  char hex[65];
  const char *full = HDR "every 10\n# comment\n\n"
    "@0 tool road   # trailing comment\n@0 pan 0 0\n@1 down 1919 1599\n"
    "@1 cdown 8 8\n@2 drag 8 8\n@2 up 8 8\n@3 tax 20\n@4 priority 4\n"
    "@5 speed 0\n@5 resume\n@6 pause\n@6 resume\n@7 option sound 1\n"
    "@8 disaster monster\n@99 disaster earthquake\n";

  good("all events", full, 15);
  if (mps_parse(full, (long)strlen(full), &s) == 0) {
    if (strcmp(s.name, "t") || s.start != MPS_START_GENERATE ||
        s.start_n != 1 || s.seed != 1 || s.frames != 100 ||
        s.every != 10 || s.priority != 2 || s.speed != 3 ||
        s.opt[MPS_OPT_AUTOBUDGET] != 1 || s.opt[MPS_OPT_AUTOGOTO] != 0 ||
        s.ev[0].kind != MPS_EV_TOOL || s.ev[0].a != 9 ||
        s.ev[2].kind != MPS_EV_DOWN || s.ev[2].a != 1919 ||
        s.ev[2].b != 1599 || s.ev[2].line != 21) {
      printf("FAIL all events: fields\n");
      failures++;
    }
    mps_free(&s);
  }
  good("header only", HDR, 0);
  good("frames 2^31-1", "micropolis-script 1\nname t\nstart generate 1\n"
       "seed 1\nframes 2147483647\npriority 2\nspeed 3\n"
       "option autobudget 1\noption autogoto 0\noption autobulldoze 1\n"
       "option disasters 0\noption sound 0\noption animation 1\n"
       "option messages 1\noption notices 1\n", 0);
  good("max seed", "micropolis-script 1\nname t\nstart city kobe.cty\n"
       "seed 4294967295\nframes 1\npriority 0\nspeed 0\n"
       "option autobudget 0\noption autogoto 0\noption autobulldoze 0\n"
       "option disasters 0\noption sound 0\noption animation 0\n"
       "option messages 0\noption notices 0\n", 0);
  good("scenario", "micropolis-script 1\nname t\nstart scenario 8\n"
       "seed 0\nframes 1\npriority 0\nspeed 0\n"
       "option notices 0\noption messages 0\noption animation 0\n"
       "option sound 0\noption disasters 0\noption autobulldoze 0\n"
       "option autogoto 0\noption autobudget 0\n", 0);

  bad("empty", "", "empty script");
  bad("no version", "name t\n", "first line must be");
  bad("version 2", "micropolis-script 2\n", "out of range");
  bad("no final LF", HDR "@1 tax 1", "no line end");
  bad("CR", "micropolis-script 1\r\n", "printable ASCII");
  bad("tab", HDR "@1\ttax 1\n", "printable ASCII");
  bad("long line", HDR "# ................................................"
      "..........................................................."
      "............\n", "longer than 120");
  bad("missing option", "micropolis-script 1\nname t\nstart generate 1\n"
      "seed 1\nframes 100\npriority 2\nspeed 3\n", "missing option");
  bad("missing seed", "micropolis-script 1\nname t\nstart generate 1\n"
      "frames 100\npriority 2\nspeed 3\n", "missing header line 'seed'");
  bad("repeated", HDR "seed 2\n", "repeated header line");
  bad("header after event", HDR "@1 tax 1\nevery 2\n", "after the first event");
  bad("bad name", "micropolis-script 1\nname T\n", "a-z, 0-9");
  bad("long name", "micropolis-script 1\nname aaaaaaaaaaaaaaaaaaaaaaaaa\n",
      "longer than 24");
  bad("city path", "micropolis-script 1\nstart city ../x.cty\n", "not a path");
  bad("scenario 9", "micropolis-script 1\nstart scenario 9\n", "out of range");
  bad("seed too big", "micropolis-script 1\nseed 4294967296\n", "seed out of range");
  bad("frames 0", "micropolis-script 1\nframes 0\n", "out of range");
  bad("frames 2^31", "micropolis-script 1\nframes 2147483648\n", "out of range");
  bad("frames 2^32+1", "micropolis-script 1\nframes 4294967297\n", "out of range");
  bad("frames 9999999999", "micropolis-script 1\nframes 9999999999\n", "out of range");
  bad("tax 2^32+3", HDR "@1 tax 4294967299\n", "out of range");
  bad("frame 2^32", HDR "@4294967296 tax 1\n", "out of range");
  bad("unknown header", "micropolis-script 1\nfoo 1\n", "unknown header");
  bad("frames go down", HDR "@5 tax 1\n@4 tax 2\n", "must not go down");
  bad("at last frame", HDR "@100 tax 1\n", "never runs");
  bad("unknown tool", HDR "@1 tool laser\n", "unknown tool");
  bad("x off map", HDR "@1 down 1920 0\n", "out of range");
  bad("y off map", HDR "@1 down 0 1600\n", "out of range");
  bad("negative", HDR "@1 down -1 0\n", "out of range");
  bad("tax 21", HDR "@1 tax 21\n", "out of range");
  bad("not a number", HDR "@1 tax 1x\n", "not a number");
  bad("extra word", HDR "@1 pause now\n", "wrong number of words");
  bad("aircrash", HDR "@1 disaster aircrash\n", "NO_AIRCRASH");
  bad("budget", HDR "@1 budget continue\n", "reserved");
  bad("fund", HDR "@1 fund road 50\n", "reserved");
  bad("save", HDR "@1 save 1\n", "reserved");
  bad("unknown event", HDR "@1 jump\n", "unknown event");

  /* SHA-256 of "abc" (FIPS 180-4 example) and of 56 bytes, which needs a
     second padding block. */
  mps_sha256_hex((const unsigned char *)"abc", 3, hex);
  if (strcmp(hex, "ba7816bf8f01cfea414140de5dae2223"
                  "b00361a396177a9cb410ff61f20015ad")) {
    printf("FAIL sha256 abc: %s\n", hex);
    failures++;
  }
  mps_sha256_hex((const unsigned char *)
    "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, hex);
  if (strcmp(hex, "248d6a61d20638b8e5c026930c3e6039"
                  "a33ce45964ff2167f6ecedd419db06c1")) {
    printf("FAIL sha256 448 bits: %s\n", hex);
    failures++;
  }
  /* FNV-1a of "a" is the published 0xe40c292c. */
  if (mps_fnv(MPS_FNV_BASIS, (const unsigned char *)"a", 1) != 0xe40c292cUL) {
    printf("FAIL fnv\n");
    failures++;
  }
  /* The chain is FNV-1a over 16 big-endian bytes. */
  {
    unsigned char b[16] = {0,0,0,0, 0,0,0,1, 0x12,0x34,0x56,0x78,
                           0x9a,0xbc,0xde,0xf0};
    if (mps_chain(0, 1, 0x12345678UL, 0x9abcdef0UL) !=
        mps_fnv(MPS_FNV_BASIS, b, 16)) {
      printf("FAIL chain\n");
      failures++;
    }
  }

  if (failures) {
    printf("mps_test: %d FAILED\n", failures);
    return 1;
  }
  printf("mps_test: all passed\n");
  return 0;
}
