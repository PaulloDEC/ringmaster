// SurfSprites_CheckReset @ 100161c0
// callees:

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void SurfSprites_CheckReset(void)

{
  int iVar1;
  undefined4 *puVar2;
  int iVar3;
  
  iVar1 = cv_SurfSprites;
  if (cv_SurfSprites != DAT_10044158) {
    puVar2 = &DAT_101219cc;
    iVar3 = 0x400;
    do {
      *puVar2 = 0;
      puVar2 = puVar2 + 0x44;
      iVar3 = iVar3 + -1;
    } while (iVar3 != 0);
    _DAT_101658c4 = 0;
    _DAT_101658c0 = 0;
    _DAT_101658c8 = 0;
    if ((0x400 < iVar1) || (_DAT_101658cc = iVar1, iVar1 < 0)) {
      _DAT_101658cc = 0x400;
    }
    DAT_101218b8 = 0;
  }
  DAT_10044158 = iVar1;
  return;
}

