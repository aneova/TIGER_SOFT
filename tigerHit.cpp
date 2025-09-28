#include "tigerHit.h"
#include <cstdio>
#include <iostream>

ClassImp(tigerHit)

// === ctors ===
tigerHit::tigerHit()
: tID(0),
  channelID(0),
  frameID(0),
  tCoarse(0),
  tFine(0),
  eFine(0),
  detID(0),
  stripID(0),
  flag(0)
{}

tigerHit::tigerHit(
    short unsigned int gemrocID,
    short unsigned int tigerID,
    short unsigned int chID,
    long  unsigned int frID,
          unsigned int tC,
    short unsigned int tF,
    short unsigned int eF
)
: tID(static_cast<unsigned char>(gemrocID * 8 + tigerID)),
  channelID(static_cast<unsigned int>(chID)),
  frameID(static_cast<long long>(frID)),
  tCoarse(static_cast<unsigned int>(tC)),
  tFine(static_cast<unsigned short>(tF)),
  eFine(static_cast<unsigned short>(eF)),
  detID(0),
  stripID(0),
  flag(0)
{}

// === methods ===
void tigerHit::PrintHit(bool inlineprint)  // ВАЖНО: без const, чтобы совпадало с объявлением в .h
{
    char s[256];
    if (inlineprint) {
        std::snprintf(
            s, sizeof(s),
            "tID: %2u   chID: %4u   frameID: %9lld   tCoarse: %6u   tFine: %5u   eFine: %5u   detID: %3u   stripID: %5u",
            (unsigned)tID, (unsigned)channelID, (long long)frameID,
            (unsigned)tCoarse, (unsigned)tFine, (unsigned)eFine,
            (unsigned)detID, (unsigned)stripID
        );
    } else {
        std::snprintf(
            s, sizeof(s),
            "\t %2u   %4u   %9lld   %6u   %5u   %5u   %3u   %5u",
            (unsigned)tID, (unsigned)channelID, (long long)frameID,
            (unsigned)tCoarse, (unsigned)tFine, (unsigned)eFine,
            (unsigned)detID, (unsigned)stripID
        );
    }
    std::cout << s << std::endl;
}

void tigerHit::SetMM(unsigned char MMd, unsigned int MMs)
{
    detID  = MMd;
    stripID = MMs;
    flag = 1;
}
