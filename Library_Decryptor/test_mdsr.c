#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mdsr.h"
#include "test_vectors.h"
static size_t unhex(const char *s, uint8_t *o){size_t n=0;while(s[0]&&s[1]){unsigned v;sscanf(s,"%2x",&v);o[n++]=(uint8_t)v;s+=2;}return n;}
int main(void){
  int fail=0; size_t i;
  for(i=0;i<sizeof vectors/sizeof vectors[0];i++){
    uint8_t k[256],p[4096],c[4096],o[4096]; size_t kl=unhex(vectors[i].key,k),pl=unhex(vectors[i].plain,p); unhex(vectors[i].cipher,c);
    mdsr_ctx ctx; mdsr_init(&ctx,k,(uint32_t)kl);
    mdsr_encrypt(&ctx,p,o,pl); if(memcmp(o,c,pl)){printf("vector %zu: encrypt FAIL\n",i);fail=1;}
    mdsr_decrypt(&ctx,c,o,pl); if(memcmp(o,p,pl)){printf("vector %zu: decrypt FAIL\n",i);fail=1;}
  }
  printf(fail?"FAILED\n":"all %zu vectors OK\n",sizeof vectors/sizeof vectors[0]);
  return fail;
}
