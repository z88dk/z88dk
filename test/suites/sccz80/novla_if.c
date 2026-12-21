/* Preprocessor observation of the C11 6.10.8.3 feature-denial macros. */
#if !defined(__STDC_NO_VLA__) || __STDC_NO_VLA__ != 1
#error __STDC_NO_VLA__ must be 1
#endif
#if !defined(__STDC_NO_ATOMICS__) || __STDC_NO_ATOMICS__ != 1
#error __STDC_NO_ATOMICS__ must be 1
#endif
#if !defined(__STDC_NO_COMPLEX__) || __STDC_NO_COMPLEX__ != 1
#error __STDC_NO_COMPLEX__ must be 1
#endif
#if !defined(__STDC_NO_THREADS__) || __STDC_NO_THREADS__ != 1
#error __STDC_NO_THREADS__ must be 1
#endif
int novla_seen = __STDC_NO_VLA__;
