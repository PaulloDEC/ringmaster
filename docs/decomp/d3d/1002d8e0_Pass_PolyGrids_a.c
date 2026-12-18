// Pass_PolyGrids_a @ 1002d8e0
// callees: DebugPrint@1001aab0 FUN_1002c1f0@1002c1f0 FUN_100374b0@100374b0

void Pass_PolyGrids_a(void)

{
  int iVar1;
  undefined *puVar2;
  uint uVar3;
  
  if (cv_DrawPolyGrids != 0) {
    puVar2 = FUN_100374b0();
    uVar3 = 0;
    *(undefined4 *)(puVar2 + 0x31c) = 0;
    if (*(int *)(puVar2 + 0x2fc) != 0) {
      do {
        iVar1 = *(int *)(*(int *)(puVar2 + 0x2f8) + uVar3 * 4);
        if (((*(byte *)(iVar1 + 0x28) & 1) != 0) &&
           ((DAT_1016655c == 0 || ((*(byte *)(iVar1 + 0x2c) & 8) == 0)))) {
          if (*(char *)(iVar1 + 0x3b) == -1) {
            FUN_1002c1f0(0x10166108,iVar1);
          }
          else if (*(uint *)(puVar2 + 0x31c) < *(uint *)(puVar2 + 0x32c)) {
            *(int *)(*(int *)(puVar2 + 0x318) + *(uint *)(puVar2 + 0x31c) * 4) = iVar1;
            *(int *)(puVar2 + 0x31c) = *(int *)(puVar2 + 0x31c) + 1;
          }
          else {
            DebugPrint(1,(byte *)s_Set___s__overflowed_10046008,*(undefined4 *)(puVar2 + 0x330));
          }
        }
        uVar3 = uVar3 + 1;
      } while (uVar3 < *(uint *)(puVar2 + 0x2fc));
    }
  }
  return;
}

