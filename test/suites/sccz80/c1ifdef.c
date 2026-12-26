#define KEEP 1
#ifdef KEEP
int from_define = 2;
#else
int from_define = 9;
#endif
#ifdef YES
int from_dash = 3;
#else
int from_dash = 8;
#endif
#ifdef NOPE
int from_absent = 7;
#endif
#ifndef KEEP
int from_ndef = 6;
#endif
#undef KEEP
#ifdef KEEP
int from_undef = 5;
#else
int from_undef = 4;
#endif
