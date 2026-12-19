/*
	006 - Exomizer 2 decompressor (UnExo)
	CPCRSLIB demo
	
	zcc +cpc -lndos -create-app -Cz--audio -lm rs006.c
 */

#include <arch/cpc/cpc.h>
extern unsigned char binary_data[];
#asm
._binary_data
   BINARY "tonteria.exp"
#endasm

int main(void){
	cpc_SetModo(1);
	// UnExo disables interrupts while processing file.
	cpc_UnExo(binary_data,0xc000);

	while (1) {}
}
