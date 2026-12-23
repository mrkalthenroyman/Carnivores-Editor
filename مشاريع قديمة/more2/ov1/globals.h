// globals.h
// المتغيرات العامة للمحرك التي لا تعتمد على نظام التشغيل (منقولة من Hunt.h دون تغيير).
// ملاحظة للمراجعة لاحقاً: KeysName معرَّف [256][24] داخل _MAIN_ و[128][24] خارجه (عدم تطابق).
#ifndef CARNIVORES_GLOBALS_H
#define CARNIVORES_GLOBALS_H

#include "types.h"
#include "defs.h"

_EXTORNOT   char logt[128];
_EXTORNOT   float BackViewR;
_EXTORNOT   int   BackViewRR;
_EXTORNOT   int   UnderWaterT;
_EXTORNOT   BOOL    blActive;
_EXTORNOT   BYTE    KeyboardState[256];
_EXTORNOT   int     KeyFlags, MenuSelect, LastMenuSelect, _shotcounter;
_EXTORNOT   TMessageList MessageList;
_EXTORNOT   char    ProjectName[128];
_EXTORNOT   int     GameState, _GameState, MenuState;
_EXTORNOT   TSFX    fxMenuGo, fxMenuMov, fxCall[3], fxScream[4];
_EXTORNOT   TSFX    fxMenuAmb, fxUnderwater, fxWaterIn, fxWaterOut, fxJump, fxStep[3], fxRun[3];
//========== map =====================//
_EXTORNOT   byte HMap[ctMapSize][ctMapSize];
_EXTORNOT   byte HMap2[ctMapSize][ctMapSize];
_EXTORNOT   byte HMapO[ctMapSize][ctMapSize];
_EXTORNOT   byte FMap[ctMapSize][ctMapSize];
_EXTORNOT   byte LMap[ctMapSize][ctMapSize];
_EXTORNOT   byte TMap1[ctMapSize][ctMapSize];
_EXTORNOT   byte TMap2[ctMapSize][ctMapSize];
_EXTORNOT   byte OMap[ctMapSize][ctMapSize];
_EXTORNOT   byte FogsMap[256][256];
_EXTORNOT   byte AmbMap[256][256];
_EXTORNOT   TFogEntity  FogsList[256];
_EXTORNOT   TWind       Wind;
_EXTORNOT   TShip       Ship;
_EXTORNOT   TShipTask   ShipTask;
_EXTORNOT   int SkyR, SkyG, SkyB, WaterR, WaterG, WaterB, WaterA,
                SkyTR,SkyTG,SkyTB, CurFogColor;
_EXTORNOT   int RandomMap[32][32];
_EXTORNOT   WORD SkyPic[256*256];
_EXTORNOT   WORD SkyFade[9][128*128];
_EXTORNOT   BYTE SkyMap[128*128];
_EXTORNOT   TEXTURE* Textures[256];
_EXTORNOT   TAmbient Ambient[256];
_EXTORNOT   TSFX     RandSound[256];
//========= GAME ====================//
_EXTORNOT int TargetDino, TargetArea, TargetWeapon, 
              TrophyTime, ObservMode, Tranq, ShotsLeft, ObjectsOnLook;
_EXTORNOT Vector3d answpos;
_EXTORNOT int answtime;
_EXTORNOT BOOL ScentMode, CamoMode, RadarMode, LockLanding, TrophyMode;
_EXTORNOT TTrophyRoom TrophyRoom;
_EXTORNOT TPlayerR PlayerR[16];
_EXTORNOT TPicture LandPic,DinoPic,DinoPicM, MapPic, WepPic;
_EXTORNOT TText DinoText, LandText, WepText, 
                RadarText, ScentText, ComfText, TranqText, ObserText;
_EXTORNOT TLandingList LandingList;
//======== MODEL ======================//
_EXTORNOT TObject  MObjects[256];
_EXTORNOT TModel* mptr;
_EXTORNOT TWeapon Weapon;
_EXTORNOT int   OCount, iModelFade, iModelBaseFade, Current;
_EXTORNOT Vector3d  rVertex[1024];
_EXTORNOT TObj      gObj[1024];
_EXTORNOT Vector2di gScrp[1024];
//============= Characters ==============//
_EXTORNOT TPicture  PausePic, ExitPic, TrophyExit, TrophyPic, BulletPic;
_EXTORNOT TModel* SunModel;
_EXTORNOT TModel *CompasModel;
_EXTORNOT TModel *Binocular;
_EXTORNOT TDinoInfo DinoInfo[16];
_EXTORNOT TWeapInfo WeapInfo[8];
_EXTORNOT TCharacterInfo ShipModel;
_EXTORNOT int ChCount,ExpCount,
              ShotDino, TrophyBody;
_EXTORNOT TCharacterInfo WindModel;
_EXTORNOT TCharacterInfo ExplodInfo;
_EXTORNOT TCharacterInfo PlayerInfo;
_EXTORNOT TCharacterInfo ChInfo[64];
_EXTORNOT TCharacter     Characters[256];
_EXTORNOT TExplosion     Explosions[256];
_EXTORNOT TDemoPoint     DemoPoint;
_EXTORNOT TPlayer        Players[16];
_EXTORNOT Vector3d       PlayerPos, CameraPos;
//_EXTORNOT   LPDIRECTINPUT lpDI;
_EXTORNOT   void* lpVideoRAM;
_EXTORNOT   BOOL DirectActive, FULLSCREEN, RestartMode;
_EXTORNOT   BOOL LoDetailSky;
_EXTORNOT   int  WinW,WinH,WinEX,WinEY,VideoCX,VideoCY,iBytesPerLine,ts,r,MapMinY;
_EXTORNOT   float CameraW,CameraH,Soft_Persp_K, stepdy, stepdd;
_EXTORNOT   CLIPPLANE ClipA,ClipB,ClipC,ClipD,ClipZ,ClipW;
_EXTORNOT   int u,vused, CCX, CCY;
_EXTORNOT   DWORD Mask1,Mask2;
_EXTORNOT   EPoint VMap[128][128];
_EXTORNOT   EPoint VMap2[128][128];
_EXTORNOT   EPoint ev[3];
_EXTORNOT   ClipPoint cp[16];
_EXTORNOT   ClipPoint hleft,hright;
_EXTORNOT   void  *HLineT;
_EXTORNOT   int   rTColor;
_EXTORNOT   int   SKYMin, SKYDTime, FadeL, GlassL, ctViewR, 
                  dFacesCount, ReverseOn, TDirection;
_EXTORNOT   WORD  FadeTab[65][0x8000];
_EXTORNOT   BYTE    MenuMap[300][400];
_EXTORNOT   int     PrevTime, TimeDt, T, Takt, RealTime, StepTime, MyHealth, ExitTime,
                    CallLockTime, NextCall;
_EXTORNOT   float   DeltaT;
_EXTORNOT   float   CameraX, CameraY, CameraZ, CameraAlpha, CameraBeta;
_EXTORNOT   float   PlayerX, PlayerY, PlayerZ, PlayerAlpha, PlayerBeta, 
                    HeadY, HeadBackR, HeadBSpeed, HeadAlpha, HeadBeta,
                    SSpeed,VSpeed,RSpeed,YSpeed;      
_EXTORNOT   Vector3d PlayerNv;
_EXTORNOT   float   ca,sa,cb,sb, wpnDAlpha, wpnDBeta;
_EXTORNOT   void    *lpVideoBuf, *lpMenuBuf, *lpMenuBuf2, *lpTextureAddr;
_EXTORNOT   int     DivTbl[10240];
_EXTORNOT   Vector3d  v[3];
_EXTORNOT   ScrPoint  scrp[3];
_EXTORNOT   MScrPoint mscrp[3];
_EXTORNOT   Vector3d  nv, waterclipbase;
_EXTORNOT   struct _t {
              int fkForward, fkBackward, fkUp, fkDown, fkLeft, fkRight, fkFire, fkShow, fkSLeft, fkSRight, fkStrafe, fkJump, fkRun, fkCrouch, fkCall, fkBinoc;
	} KeyMap;
_EXTORNOT BOOL WATERANI,Clouds,SKY,GOURAUD,
               MODELS,TIMER,BITMAPP,MIPMAP,
               NOCLIP,CLIP3D,NODARKBACK,CORRECTION, LOWRESTX, 
			   FOGENABLE, FOGON, CAMERAINFOG, 
               WATERREVERSE,waterclip,UNDERWATER, NeedWater,
               SWIM, FLY, PAUSE, OPTICMODE, BINMODE, EXITMODE, MapMode, RunMode;
_EXTORNOT int  CameraFogI;
_EXTORNOT int OptAgres, OptDens, OptSens, OptRes, OptText, OptSys, WaitKey, OPT_ALPHA_COLORKEY;
_EXTORNOT BOOL SHADOWS3D,REVERSEMS;
_EXTORNOT BOOL SLOW, DEBUG, MORPHP, MORPHA;
//========== for 3d hardware =============//
_EXTORNOT BOOL HARD3D;
#ifdef _MAIN_
_EXTORNOT char KeysName[256][24] = {
"...",
"Esc",
"1",
"2",
"3",
"4",
"5",
"6",
"7",
"8",
"9",
"0",
"-",
"=",
"BSpace",
"Tab",
"Q",
"W",
"E",
"R",
"T",
"Y",
"U",
"I",
"O",
"P",
"[",
"]",
"Enter",
"Ctrl",
"A",
"S",
"D",
"F",
"G",
"H",
"J",
"K",
"L",
";",
"'",
"~",
"Shift",
"\\",
"Z",
"X",
"C",
"V",
"B",
"N",
"M",
",",
".",
"/",
"Shift",
"*",
"Alt",
"Space",
"CLock",
"F1",
"F2",
"F3",
"F4",
"F5",
"F6",
"F7",
"F8",
"F9",
"F10",
"NLock",
"SLock",
"Home",
"Up",
"PgUp",
"-",
"Left",
"Midle",
"Right",
"+",
"End",
"Down",
"PgDn",
"Ins",
"Del",
"",
"",
"",
"F11",
"F12",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"",
"Mouse1",
"Mouse2",
"Mouse3",
"<?>",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "",
"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""
	};
#else
   _EXTORNOT char KeysName[128][24];
#endif

#endif // CARNIVORES_GLOBALS_H
