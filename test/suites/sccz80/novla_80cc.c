/* A direct 80cc compile does not define __STDC_NO_VLA__. */
#ifdef __STDC_NO_VLA__
#error 80cc must not define __STDC_NO_VLA__
#endif
int novla_absent;
