#define VALUE 42
label_oz: call_oz (VALUE+service)*2 : module after_call
CALL_OZ 0 \ section after_separator

label_pkg: call_pkg (VALUE+service)*2 : module after_call
CALL_PKG 0 \ section after_separator

label_fpp: fpp (VALUE+service)*2 : module after_call
FPP 0 \ section after_separator

label_invoke: invoke (VALUE+service)*2 : module after_call
INVOKE 0 \ section after_separator
