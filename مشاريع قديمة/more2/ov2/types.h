// types.h
// الطبقة 2: ثوابت وهياكل البيانات (منقولة من Hunt.h دون تغيير في الحقول أو ترتيبها).
// كثير منها يُقرأ من ملفات اللعبة مباشرة، فلا يجوز تغيير تخطيطها دون ترحيل الملفات.
#ifndef CARNIVORES_TYPES_H
#define CARNIVORES_TYPES_H

#include "platform.h"

#define ctHScale  32
#define PMORPHTIME 256
#define HiColor(R,G,B) ( ((R)<<10) + ((G)<<5) + (B) )

#define TCMAX ((128<<16)-62024)
#define TCMIN ((000<<16)+62024)


#define pi 3.1415926535f
#define ctMapSize 512




typedef struct tagMessageList {
   int timeleft;
   char mtext[256];
} TMessageList;

typedef struct tagTRGB {
     BYTE B;
     BYTE G;
     BYTE R;
} TRGB;

typedef struct _Animation {
  char aniName[32];
  int aniKPS, FramesCount, AniTime;
  short int* aniData;
} TAni;

typedef struct _VTLdata {  
  int aniKPS, FramesCount, AniTime;
  short int* aniData;
} TVTL;

typedef struct _SoundFX {
  int  length;
  short int* lpData;
} TSFX;

typedef struct _TText {
  int  Lines;
  char Text[64][128];
} TText;


typedef struct _TRD {
  int RNumber, RVolume, RFreq, RTmp;
} TRD;

typedef struct _TAmbient {
  TSFX sfx;
  TRD  rdata[16];
  int  RSFXCount;
  int  AVolume;
  int  RndTime;
} TAmbient;


typedef struct TagTEXTURE  {
  WORD DataA[128*128];
  WORD DataB[64*64];
  WORD DataC[32*32];
  WORD DataD[16*16];
  WORD SDataC[2][32*32];
} TEXTURE;



typedef struct TagVector3d {
 float x,y,z;
} Vector3d;

typedef struct TagPoint3di {
 int x,y,z;
} TPoint3di;

typedef struct TagVector2di {
 int x,y;
} Vector2di;

typedef struct TagVector2df {
 float x,y;
} Vector2df;


typedef struct TagScrPoint {
 int x,y, tx,ty,
	 Light, z, r2, r3;
} ScrPoint;

typedef struct TagMScrPoint {
 int x,y, tx,ty;	 
} MScrPoint;

typedef struct tagClipPlane {
   Vector3d v1,v2,nv;   
} CLIPPLANE;





typedef struct TagEPoint {
  Vector3d v;
  int  DFlags, scrx, scry, Light;
  float Fog;
} EPoint;


typedef struct TagClipPoint {
  EPoint ev;
  float tx, ty;
} ClipPoint;


//================= MODEL ========================
typedef struct _Point3d {
	float x; 
	float y; 
	float z;
	short owner; 
	short hide;
} TPoint3d;



typedef struct _Face {
   int v1, v2, v3;   
#ifdef _d3d
   float tax, tbx, tcx, tay, tby, tcy;
#else
   int   tax, tbx, tcx, tay, tby, tcy;
#endif
   WORD Flags,DMask;
   int Distant, Next, group;
   char reserv[12];  
} TFace;


typedef struct _Facef {
   int v1, v2, v3;   
   float tax, tbx, tcx, tay, tby, tcy;
   WORD Flags,DMask;
   int Distant, Next, group;
   char reserv[12];  
} TFacef;



typedef struct _Obj {
   char OName [32];
   float ox; 
   float oy;
   float oz;
   short owner; 
   short hide;
} TObj;


typedef struct TagMODEL {
    int VCount, FCount, TextureSize, TextureHeight;
    TPoint3d gVertex[1024];    
	union {
     TFace    gFace  [1024];
	 TFacef   gFacef [1024];
	};
    WORD     *lpTexture, *lpTexture2, *lpTexture3;
#ifdef _d3d
	int      VLight[1024];
#else
	float    VLight[1024];
#endif
} TModel;


//=========== END MODEL ==============================//


typedef struct _ObjInfo {
   int  Radius;
   int  YLo, YHi;
   int  linelenght, lintensity;
   int  circlerad, cintensity;
   int  flags;
   int  GrRad;
   int  LastAniTime;
   BYTE res[24];
} TObjInfo;

typedef struct TagObject {
   TObjInfo info;
   TModel  *model;
   TVTL    vtl;
} TObject;


typedef struct _TCharacterInfo {
  char ModelName[32];
  int AniCount,SfxCount;
  TModel* mptr;
  TAni Animation[64];
  TSFX SoundFX[64];
  int  Anifx[64];
} TCharacterInfo;

typedef struct _TWeapon {
  TCharacterInfo chinfo;
  int state, FTime;
  float shakel;
} TWeapon;



typedef struct _TExplosion {
    Vector3d pos, rpos;
    int EType, FTime;
} TExplosion;




typedef struct _TCharacter  {
  int CType;
  TCharacterInfo *pinfo;
  int StateF;
  int State;
  int NoWayCnt, NoFindCnt, AfraidTime, tgtime;
  int PPMorphTime, PrevPhase,PrevPFTime, Phase, FTime;
  
  float vspeed, rspeed, bend, scale;
  int Slide; 
  float slidex, slidez;
  float tgx, tgz;

  Vector3d pos, rpos;
  float tgalpha, alpha, beta, 
        tggamma,gamma, 
        lookx, lookz;
  int Health;
} TCharacter;



typedef struct tagPlayer {  
  BOOL Active;
  unsigned int IPaddr;
  Vector3d pos;
  float alpha, beta, vspeed;
  int kbState;
  char NickName[16];
} TPlayer;


typedef struct _TDemoPoint {
  Vector3d pos;
  int DemoTime, CIndex;
} TDemoPoint;

typedef struct tagLevelDef {  
    char FileName[64];
    char MapName[128];
    DWORD DinosAvail;
    WORD *lpMapImage;
} TLevelDef;


typedef struct tagShipTask {
  int tcount;
  int clist[255];
} TShipTask;

typedef struct tagShip {  
  Vector3d pos, rpos, tgpos, retpos;
  float alpha, tgalpha, speed, rspeed, DeltaY;
  int State, cindex, FTime;
} TShip;


typedef struct tagLandingList {
  int PCount;
  Vector2di list[64];
} TLandingList;


typedef struct _TPlayerR {
	char PName[128];
	int  RegNumber;
	int  Score, Rank;
} TPlayerR;

typedef struct _TTrophyItem {
  int ctype, weapon, phase,
	  height, weight, score,
	  date, time;
  float scale, range;
  int r1, r2, r3, r4;
} TTrophyItem;


typedef struct _TStats {
	int smade, ssucces;
	float path, time;
} TStats;


typedef struct _TTrophyRoom {
  char PlayerName[128];
  int  RegNumber;
  int  Score, Rank;

  TStats Last, Total;
    
  TTrophyItem Body[24];
} TTrophyRoom;



typedef struct _TDinoInfo {
	LPSTR Name;
	int Health0;
	BOOL DangerCall;
	float Mass, Length, Radius, 
		  SmellK, HearK, LookK,
		  ShDelta;
	int   Scale0, ScaleA, BaseScore;
} TDinoInfo;


typedef struct _TWeapInfo {
	LPSTR Name;
	float Power, Prec, Loud, Rate;
	int Shots;
} TWeapInfo;



typedef struct _TFogEntity {
  int fogRGB;
  float YBegin;
  BOOL  Mortal;
  float Transp, FLimit; 
} TFogEntity;


typedef struct _TWind {
   float alpha;
   float speed;
   Vector3d nv;
} TWind;


typedef struct _TPicture {
   int W,H;
   WORD* lpImage;
} TPicture;


// ---------------- حراسة تخطيط الملفات ----------------
// أحجام مقاسة بـ gcc على 64 بت، وتطابق ما يقرؤه Resources.cpp
// (FCount<<6 للوجوه، VCount<<4 للرؤوس).
static_assert(sizeof(TPoint3d)  == 16,    "TPoint3d layout (file format)");
static_assert(sizeof(TFace)     == 64,    "TFace layout (file format)");
static_assert(sizeof(TFacef)    == 64,    "TFacef layout (file format)");
static_assert(sizeof(TObjInfo)  == 64,    "TObjInfo layout");
static_assert(sizeof(TEXTURE)   == 47616, "TEXTURE layout");
static_assert(sizeof(TTrophyItem) == 56,   "TTrophyItem layout (saved in trophy files)");
static_assert(sizeof(TStats)      == 16,   "TStats layout (saved in trophy files)");
static_assert(sizeof(TTrophyRoom) == 1516, "TTrophyRoom layout (saved in trophy files)");


#endif // CARNIVORES_TYPES_H
