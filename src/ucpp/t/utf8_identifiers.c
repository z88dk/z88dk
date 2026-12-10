/* café ünï: comments hold any bytes */
// δ line comment
R_STRING "café ü"
R_CHAR 'a'
#define größe 3
R_MACRO größe
#define ADD(ä, ö) ((ä) + (ö))
R_PARAMS ADD(1, 2)
#define STR(x) #x
R_STRINGIFY STR(größe)
#define CAT(a, b) a##b
R_PASTE CAT(grü, ße)
int naïve = größe;
#ifdef größe
R_IFDEF yes
#endif
