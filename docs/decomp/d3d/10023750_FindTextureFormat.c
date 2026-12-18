// FindTextureFormat @ 10023750
// callees:

undefined * __cdecl FindTextureFormat(int param_1,uint param_2)

{
  undefined *puVar1;
  undefined **ppuVar2;
  int *piVar3;
  uint uVar4;
  
  uVar4 = 0;
  if (param_2 != 0) {
    piVar3 = (int *)(param_1 + 8);
    ppuVar2 = (undefined **)PTR_LOOP_10045c74;
    do {
      for (; ppuVar2 != &PTR_LOOP_10045c70; ppuVar2 = (undefined **)ppuVar2[1]) {
        puVar1 = ppuVar2[2];
        if (((*(int *)(puVar1 + 0x18) == 0x10) ||
            ((*(int *)(puVar1 + 0x18) == 0x20 && (cv_32BitTextures != 0)))) &&
           ((*(int *)(puVar1 + 0x34) == piVar3[-2] &&
            ((((*(int *)(puVar1 + 0x38) == piVar3[-1] && (*(int *)(puVar1 + 0x3c) == *piVar3)) &&
              ((piVar3[2] & *(uint *)(puVar1 + 0x10)) != 0)) &&
             ((piVar3[3] & *(uint *)(puVar1 + 0x10)) == 0)))))) {
          return puVar1;
        }
      }
      uVar4 = uVar4 + 1;
      piVar3 = piVar3 + 6;
      ppuVar2 = (undefined **)PTR_LOOP_10045c74;
    } while (uVar4 < param_2);
  }
  return (undefined *)0x0;
}

