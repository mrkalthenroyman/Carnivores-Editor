// defs.h
// ماكرو التعريف لمرة واحدة، ثم أعلام وثوابت المحرك (منقولة من Hunt.h دون تغيير).

#ifndef CARNIVORES_DEFS_H
#define CARNIVORES_DEFS_H

// Hunt.cpp يعرّف _MAIN_ قبل ضم Hunt.h، فتصبح المتغيرات العامة تعريفاً هناك وextern في غيره.
#ifdef _MAIN_
 #define _EXTORNOT
#else
 #define _EXTORNOT extern
#endif

#define kfForward     0x00000001
#define kfBackward    0x00000002
#define kfLeft        0x00000004
#define kfRight       0x00000008
#define kfLookUp      0x00000010
#define kfLookDn      0x00000020
#define kfJump        0x00000040
#define kfDown        0x00000080
#define kfCall        0x00000100
#define kfSLeft       0x00001000
#define kfSRight      0x00002000
#define kfStrafe      0x00004000
#define fmWater   0x80
#define fmReverse 0x40
#define fmNOWAY   0x20
#define sfDoubleSide         1
#define sfDarkBack           2
#define sfOpacity            4
#define sfTransparent        8
#define sfMortal        0x0010
#define sfNeedVC        0x0080
#define sfDark          0x8000
#define ofPLACEWATER       1
#define ofPLACEGROUND      2
#define ofPLACEUSER        4
#define ofANIMATED         0x80000000
#define csONWATER          0x00010000
#define MAX_HEALTH         128000
#define HUNT_EAT      0
#define HUNT_BREATH   1
#define HUNT_FALL     2
#define HUNT_KILL     3

#endif // CARNIVORES_DEFS_H
