/* Preprocessor observation of __STDC_NO_VLA__. */
#if !defined(__STDC_NO_VLA__) || __STDC_NO_VLA__ != 1
#error __STDC_NO_VLA__ must be 1
#endif
int novla_seen = __STDC_NO_VLA__;
