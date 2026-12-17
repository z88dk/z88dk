defw 1, (end-start), -3 : module after_data
dw 1, (end-start), -3 : module after_data
word 1, (end-start), -3 : module after_data

defw_be 1, (end-start), -3 : module after_data
dw_be 1, (end-start), -3 : module after_data
defdb 1, (end-start), -3 : module after_data
ddb 1, (end-start), -3 : module after_data
word_be 1, (end-start), -3 : module after_data

defp 1, (end-start), -3 : module after_data
dp 1, (end-start), -3 : module after_data
ptr 1, (end-start), -3 : module after_data

defq 1, (end-start), -3 : module after_data
dq 1, (end-start), -3 : module after_data
dword 1, (end-start), -3 : module after_data

#define VALUE 42
label: defw VALUE \ defq 9
