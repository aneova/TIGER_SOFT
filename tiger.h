/*
 * tiger.h
 *
 *  Created on: Sept 24, 2024
 *      Author: kkuzn
 */

#ifndef CODE_TIGER_H_
#define CODE_TIGER_H_

#include <TROOT.h>
#include <TChain.h>
#include <TTree.h>
#include <TString.h>
#include <TFile.h>
#include <TH2D.h>
#include <TH1D.h>

#include "tigerHit.h"

class tiger {
public :

   tiger(int grid, TTree * tree=0, const char *fn=nullptr);
   virtual ~tiger();
   long unsigned Loop(Long64_t n_tree_entry, Long64_t minFrameN=0, Long64_t maxFrameN=-1, bool debug = true);
   bool compareTime (const std::array<long long, 3>& tarr, long long frame, int tc, int windowtc);

   //TH2D * getHistoTime(){return htimeus;};

private :
   /*
   // internal variables

      // time when PulseGen starts
   int           TDAQstart_sec ;
   long long int TDAQstart_nsec;
      
      // calculated current time
   long int TDAQ_us_calc  ;

      // time info of the current and previous TP hits
   long long int times [3];
   long long int ptimes[3];
    */
   virtual Int_t    GetEntry(Long64_t entry);
   virtual Long64_t LoadTree(Long64_t entry);
   virtual void     Init(TTree *tree);
   Long64_t         m_n_treeentries;


   TString folder = "/home/annega/Downloads/"; 
   //TString folder = /"/data2/RD51data/2024/H4autumn/commonMuonTestTRun37/"; 
   //TString folder = "/data2/RD51data/2024/H4autumn/commonPeriodicTriggerTest5kHz/"; // 200 us 
   //TString file = "SubRUN_0_GEMROC_1_TL";
   //TString file = "Apr24_Run56_SubRUN_5_GEMROC_C_TL";
   TString file = "Jul25_Run125_SubRUN_0_GEMROC_C_TL";
   TString ending = ".root";
   int     m_grid;
   
   TFile * outfile;
   TTree  * outtree;
   std::vector<tigerHit> hitCollectionT;
   int createHistos();
   int saveHistos();

   TH1D * choccupancyDigi[8];
   TH2D * choccupancyVSchargeDigi[8];

   TH1D * PGtiming[4]; // dFrameCount; dTime; coarseTime distr; fineTime distr
   TH1D * PGtimingVSframeCount[2]; // dFrameCount; dTime; coarseTime distr; fineTime distr

   TH2D * MMoccupancy[10];

   //TH2D * chcorrelationTime[4];
   //TH1D * ch0dBX6;
   //TH1D * ch0inFrames;
   //TH1D * ASDbx;
   //TH1D * ASDbxDelta;
   
   std::vector<std::pair<int,int>> ASDbcn; // bcx, dbcx
   std::vector<std::pair<int,int>> t00bcn; // tabs, dbcx
   std::vector<std::pair<int,int>> t16bcn;
   std::vector<std::pair<int,int>> t22bcn;
   std::vector<std::pair<int,int>> t36bcn;
   
//   std::pair<long, std::vector<tigerHit>> hitCollectionT;
   /* ORIGINAL
   Short_t digiTigerID;
   Char_t digiChannelIDs[8];
   Char_t pulserChannelID;
   Char_t coinceChannelID;
   */
   // for digital board :
   Short_t digiTigerID[2];    //
   Short_t digiTID[2];        // gemroc*8+tigerid
   Short_t digiGemID;
   Char_t digiChannelIDs[8][2];
   Char_t pulserChannelID[2]; // channelID, tigerID
   Char_t coinceChannelID[2]; // channelID, tigerID

   //======================================================================
   // mapping structures filled with tiger::GetMMTigerMapping(const char*) :
   //
   // <gemrocID*8+tigerID, MMID>
   std::vector < std::pair<short, short> > tigerMM_map;
   //
   // <gemrocID*8+tigerID, vector<channelID, MMstrip> >
   std::vector < std::pair<short, std::vector< std::pair<unsigned char, unsigned int>> *>> tigerMM_ChannelStrip_map;
   bool missingChannelWarning;


   /*
   TH2D * htimeus;
   TH2D * hdevttimeus;
   TH2D * hNhitsVstimeus;
   TH1D * hdPrevPG_us_calc;
   */
   TTree          *fChain;   //!pointer to the analyzed TTree or TChain
   Int_t           fCurrent; //!current Tree number in a TChain

   // Declaration of leaf types
   Char_t          gemrocID;
   Short_t         tigerID;
   Char_t          chipID;
   Char_t          channelID;
   Char_t          tacID;
   Int_t           tCoarse;
   Short_t         eCoarse;
   Short_t         tFine;
   Short_t         eFine;
   Int_t           frameCount;
   Int_t           seu;
   Long64_t        frameCountLoops;
   Int_t           counterWord;

   // List of branches
   TBranch        *b_gemrocID;   //!
   TBranch        *b_tigerID;   //!
   TBranch        *b_chipID;   //!
   TBranch        *b_channelID;   //!
   TBranch        *b_tacID;   //!
   TBranch        *b_tCoarse;   //!
   TBranch        *b_eCoarse;   //!
   TBranch        *b_tFine;   //!
   TBranch        *b_eFine;   //!
   TBranch        *b_frameCount;   //!
   TBranch        *b_seu;   //!
   TBranch        *b_frameCountLoops;   //!
   TBranch        *b_counterWord;   //!
 
   const double    frameSize = 204.8e-6; // [s]

   bool GetDigiTigerMapping(); // temporary
   void WriteHitCollection(const bool debug = true, const int sorting=0);

public:
   void PrintMMTigerMapping(bool all = true);
   void SetMissingChannelWarning(bool warn) {missingChannelWarning = warn;};
   //-----------------------------
   //!!!TBD!!! move to priv
   bool GetMMTigerMapping(const char* fname); // reads Dima's mapping files into tigerMM_map and tigerMM_ChannelStrip_map
   bool FindMMinforFromMap(unsigned char tid, short unsigned int chid, unsigned int MM[2]);
   //-----------------------------


   int readASDtrigg(int nevts=-1, const char * fname = nullptr);
   //TString fnameASD = "/data2/RD51data/2024/H4autumn/commonMuonTest/events.log";

};

#endif
