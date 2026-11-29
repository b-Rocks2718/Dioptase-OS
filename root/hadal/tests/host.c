/* Run the shipping mechanical proof under the host compiler as a fast tuning check. */
#include <stdio.h>
#include "../cabinet.h"

/* Preserve the name of the failed contract on stderr for automated runs. */
int main(void){
    char *failure=prove_table();
    if (failure){ fprintf(stderr,"HADAL: %s\n",failure); return 1; }
    puts("HADAL mechanical proof passed");
    return 0;
}
