// functions.h
// تصريحات دوال المحرك (منقولة من Hunt.h دون تغيير). بعض التصريحات مكرر حرفياً بين الأقسام
// (MulVectorsVect وMulVectorsScal وSubVectors وNormVector) — مؤجَّل للتنظيف.
#ifndef CARNIVORES_FUNCTIONS_H
#define CARNIVORES_FUNCTIONS_H

#include "types.h"
#include "defs.h"

//============= functions ==========================//
void HLineTxB( void );
void HLineTxC( void );
void HLineTxGOURAUD( void );
void HLineTxModel25( void );
void HLineTxModel75( void );
void HLineTxModel50( void );
void HLineTxModel3( void );
void HLineTxModel2( void );
void HLineTxModel( void );
void HLineTDGlass75( void );
void HLineTDGlass50( void );
void HLineTDGlass25( void );
void HLineTBGlass25( void );
void SetFullScreen();
void SetVideoMode(int, int);
void SetMenuVideoMode();
void CreateDivTable();
void DrawTexturedFace();
void InitMenu();
void wait_mouse_release();
//============================== render =================================//
void ShowControlElements();
void InsertModelList(TModel* mptr, float x0, float y0, float z0, int light, float al, float bt);
void ProcessMap(int x, int y, int r);
void DrawTPlane(BOOL);
void DrawTPlaneClip(BOOL);
void ClearVideoBuf();
void DrawTrophyText(int, int);
void DrawHMap();
void RenderCharacter(int);
void RenderExplosion(int);
void RenderShip();
void RenderPlayer(int);
void RenderSkyPlane();
void RenderHealthBar();
void Render_Cross(int, int);
void Render_LifeInfo(int);
void RenderModel         (TModel*, float, float, float, int, float, float);
void RenderModelClipWater(TModel*, float, float, float, int, float, float);
void RenderModelClip     (TModel*, float, float, float, int, float, float);
void RenderNearModel     (TModel*, float, float, float, int, float, float);
void DrawPicture         (int x, int y, TPicture &pic);
void InitClips();
void InitDirectDraw();
void WaitRetrace();
//============= Characters =======================
void Characters_AddSecondaryOne(int ctype);
void AddDeadBody(TCharacter *cptr, int);
void PlaceCharacters();
void PlaceTrophy();
void AnimateCharacters();
void MakeNoise(Vector3d, float);
void CheckAfraid();
void CreateChMorphedModel(TCharacter* cptr);
void CreateMorphedObject(TModel* mptr, TVTL &vtl, int FTime);
void CreateMorphedModel(TModel* mptr, TAni *aptr, int FTime);
//=============================== Math ==================================//
void  NormVector(Vector3d&, float); 
float SGN(float);
void  DeltaFunc(float &a, float b, float d);
void  MulVectorsScal(Vector3d&, Vector3d&, float&);
void  MulVectorsVect(Vector3d&, Vector3d&, Vector3d&);
Vector3d SubVectors( Vector3d&, Vector3d& );
Vector3d RotateVector(Vector3d&);
float VectorLength(Vector3d);
int   siRand(int);
int   rRand(int);
void  CalcHitPoint(CLIPPLANE&, Vector3d&, Vector3d&, Vector3d&);
void  ClipVector(CLIPPLANE& C, int vn);
float FindVectorAlpha(float, float);
float AngleDifference(float a, float b);
int   TraceShot(float ax, float ay, float az,
                float &bx, float &by, float &bz);
int   TraceLook(float ax, float ay, float az,
                float bx, float by, float bz);
void CheckCollision(float&, float&);
float CalcFogLevel(Vector3d v);
//=================================================================//
void AddMessage(LPSTR mt);
void CreateTMap();
void ScrollWater();
void LoadSky();
void LoadSkyMap();
void LoadTexture(TEXTURE*&);
void LoadWav(char* FName, TSFX &sfx);
void LoadTextFile(TText &txt, char* FName);
WORD conv_565(WORD c);
void conv_pic(TPicture &pic);
void LoadPicture(TPicture &pic, LPSTR pname);
void LoadPictureTGA(TPicture &pic, LPSTR pname);
void LoadCharacterInfo(TCharacterInfo&, char*);
void LoadModelEx(TModel* &mptr, char* FName);
void LoadModel(TModel*&);
void LoadResources();
void SaveScreenShot();
void CreateWaterTab();
void CreateFadeTab();
void CreateVideoDIB();
void RenderLightMap();
void MulVectorsVect(Vector3d& v1, Vector3d& v2, Vector3d& r );
void MulVectorsScal(Vector3d& v1,Vector3d& v2, float& r);
Vector3d SubVectors( Vector3d& v1, Vector3d& v2 );
void NormVector(Vector3d& v, float Scale);
//============ game ===========================//
float GetLandH(float, float);
float GetLandOH(int, int);
float GetLandUpH(float, float);
float GetLandQH(float, float);
float GetLandQHNoObj(float, float);
float GetLandHObj(float, float);
void InitEngine();
void ShutDownEngine();
void ProcessSyncro();
void ProcessMenu();
void AddShipTask(int);
void LoadTrophy();
void LoadPlayersInfo();
void SaveTrophy();
void RemoveCurrentTrophy();
void MakeCall();
void MakeShot(float ax, float ay, float az,
              float bx, float by, float bz);
void AnimateProcesses();
void DoHalt(LPSTR);
void CreateLog();
void PrintLog(LPSTR l);
void CloseLog();
//========== for audio ==============//
int  AddVoice(int, short int*);
int  AddVoicev(int, short int*, int);
int  AddVoice3dv(int, short int*, float, float, float, int);
int  AddVoice3d(int, short int*, float, float, float);
void SetAmbient3d(int, short int*, float, float, float);
void SetAmbient(int, short int*, int);
void AudioSetCameraPos(float, float, float, float);
void Audio_Restore();
void AudioStop();
void ShowVideo();
void Init3DHardware();
void Activate3DHardware();
void ShutDown3DHardware();
void Render3DHardwarePosts();
void CopyHARDToDIB();
void Hardware_ZBuffer(BOOL zb);

#endif // CARNIVORES_FUNCTIONS_H
