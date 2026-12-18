// QueuePolygonDecals @ 1000d460
// callees: FUN_1000bf00@1000bf00

void QueuePolygonDecals(void)

{
  undefined4 *puVar1;
  uint *puVar2;
  uint *puVar3;
  int iVar4;
  int iVar5;
  undefined4 *puVar6;
  
  puVar6 = DAT_1011f874;
  if (DAT_1011f874 == (undefined4 *)0x0) {
    DAT_1011f874 = (undefined4 *)0x0;
    return;
  }
  do {
    puVar1 = (undefined4 *)*puVar6;
    puVar2 = (uint *)puVar6[1];
    while (puVar3 = puVar2, puVar3 != (uint *)0x0) {
      DAT_101665ec = puVar3[4];
      puVar2 = (uint *)puVar3[5];
      FUN_1000bf00(*puVar3);
      if ((*(int **)*puVar3 != (int *)0x0) && (iVar4 = **(int **)*puVar3, iVar4 != 0)) {
        iVar5 = DAT_101218b8;
        do {
          if (iVar5 < 0x400) {
            (&DAT_101208b8)[iVar5] = iVar4;
            iVar5 = DAT_101218b8 + 1;
            DAT_101218b8 = iVar5;
          }
          iVar4 = *(int *)(iVar4 + 0x10c);
        } while (iVar4 != 0);
      }
      *puVar3 = (uint)DAT_10167020;
      DAT_10167020 = puVar3;
    }
    *puVar6 = 0;
    puVar6[1] = 0;
    puVar6 = puVar1;
  } while (puVar1 != (undefined4 *)0x0);
  DAT_1011f874 = (undefined4 *)0x0;
  return;
}

