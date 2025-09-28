/*
 * tigerHit.h
 *
 *  Created on: May 13, 2025
 *      Author: kkuzn
 */

#ifndef INCLUDE_TIGERHIT_H_
#define INCLUDE_TIGERHIT_H_
#include <TObject.h>

class tigerHit : public TObject {
public:
	tigerHit();
	tigerHit(short unsigned int gemrocID,
			 short unsigned int tigerID,
			 short unsigned int chID,
			 long  unsigned int frID,  // frameCountLoops*65536+frameCount
			       unsigned int tC,
		     short unsigned int tF,
		     short unsigned int eF);
	~tigerHit(){};
	              void PrintHit (bool inlineprint=false);
		          void    SetMM (unsigned char MMd, unsigned int MMs);

		 long long int GetFrameID()   {return frameID;  };
	      unsigned int GetTCoarse()   {return tCoarse;  };
	short unsigned int GetTFine()     {return tFine;    };
	short unsigned int GetEFine()     {return eFine;    };
	     unsigned char GetChannelID() {return channelID;};
	     unsigned char GetTID()       {return tID;      };
	     unsigned char GetMMID()      {return detID;    };
	     unsigned int  GetStrip()     {return stripID;  };

	 static bool OrderMM(const tigerHit& hita, const tigerHit& hitb){
	       unsigned char a = hita.detID;
	       unsigned char b = hitb.detID;
	       if(a!=b) return a<b;
	       return hita.stripID<hitb.stripID;
	     };


private:
		 unsigned char tID;        // chip id = gemrocID*8+tigerID
		 unsigned char channelID;
		 long long int frameID;    // frameCountLoops*65536+frameCount
		  unsigned int tCoarse;
	unsigned short int tFine;
	unsigned short int eFine;
		 unsigned char detID;       // MM
		  unsigned int stripID;     // MMStrip
		 unsigned char flag;        // 0 - no MM info; 1 - MM assigned
		  ClassDef (tigerHit,1)
};


#endif /* INCLUDE_TIGERHIT_H_ */
