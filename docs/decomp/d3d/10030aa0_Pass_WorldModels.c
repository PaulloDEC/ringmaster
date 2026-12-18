// Pass_WorldModels @ 10030aa0
// callees: DebugPrint@1001aab0 FUN_10030900@10030900 FUN_1001bf30@1001bf30 FUN_100374b0@100374b0 FUN_1001bde0@1001bde0 FUN_1000b040@1000b040

void Pass_WorldModels(void)

{
  undefined *puVar1;
  int iVar2;
  int iVar3;
  uint uVar4;
  float *pfVar5;
  undefined4 *puVar6;
  float *pfVar7;
  undefined4 *puVar8;
  uint uStack_8c;
  float local_80 [16];
  undefined4 local_40 [16];
  
  puVar1 = FUN_100374b0();
  uVar4 = 0;
  *(undefined4 *)(puVar1 + 700) = 0;
  if (*(int *)(puVar1 + 0x29c) != 0) {
    do {
      iVar3 = *(int *)(*(int *)(puVar1 + 0x298) + uVar4 * 4);
      if (((*(byte *)(iVar3 + 0x28) & 1) != 0) &&
         ((DAT_1016655c == 0 || ((*(byte *)(iVar3 + 0x2c) & 8) == 0)))) {
        if ((*(int *)(**(int **)(iVar3 + 0x140) + 0x50) == 0) ||
           ((*(byte *)(*(int *)(**(int **)(**(int **)(iVar3 + 0x140) + 0x4c) + 0x14) + 0x4c) & 8) ==
            0)) {
          pfVar5 = (float *)&DAT_10166264;
          pfVar7 = local_80;
          for (iVar2 = 0x10; iVar2 != 0; iVar2 = iVar2 + -1) {
            *pfVar7 = *pfVar5;
            pfVar5 = pfVar5 + 1;
            pfVar7 = pfVar7 + 1;
          }
          puVar6 = &DAT_10166324;
          puVar8 = local_40;
          for (iVar2 = 0x10; iVar2 != 0; iVar2 = iVar2 + -1) {
            *puVar8 = *puVar6;
            puVar6 = puVar6 + 1;
            puVar8 = puVar8 + 1;
          }
          FUN_1000b040((float *)&DAT_10166264,local_80,(float *)(iVar3 + 0x144));
          FUN_1000b040((float *)&DAT_10166324,(float *)&DAT_101662a4,(float *)&DAT_10166264);
          FUN_1001bde0(0);
          local_80[0] = (DAT_10166544 * *(float *)(iVar3 + 0x1ac) +
                         DAT_10166540 * *(float *)(iVar3 + 0x1a8) +
                         DAT_1016653c * *(float *)(iVar3 + 0x1a4) + *(float *)(iVar3 + 0x1b0)) *
                        (1.0 / (DAT_10166544 * *(float *)(iVar3 + 0x1bc) +
                                DAT_10166540 * *(float *)(iVar3 + 0x1b8) +
                                DAT_1016653c * *(float *)(iVar3 + 0x1b4) + *(float *)(iVar3 + 0x1c0)
                               ));
          FUN_10030900();
          FUN_1001bf30(0);
          pfVar5 = local_80;
          pfVar7 = (float *)&DAT_10166264;
          for (iVar3 = 0x10; pfVar5 = pfVar5 + 1, iVar3 != 0; iVar3 = iVar3 + -1) {
            *pfVar7 = *pfVar5;
            pfVar7 = pfVar7 + 1;
          }
          puVar6 = local_40;
          puVar8 = &DAT_10166324;
          for (iVar3 = 0x10; puVar6 = puVar6 + 1, iVar3 != 0; iVar3 = iVar3 + -1) {
            *puVar8 = *puVar6;
            puVar8 = puVar8 + 1;
          }
          uVar4 = uStack_8c;
        }
        else if (*(uint *)(puVar1 + 700) < *(uint *)(puVar1 + 0x2cc)) {
          *(int *)(*(int *)(puVar1 + 0x2b8) + *(uint *)(puVar1 + 700) * 4) = iVar3;
          *(int *)(puVar1 + 700) = *(int *)(puVar1 + 700) + 1;
        }
        else {
          DebugPrint(1,(byte *)s_Set___s__overflowed_10046008,*(undefined4 *)(puVar1 + 0x2d0));
        }
      }
      uVar4 = uVar4 + 1;
    } while (uVar4 < *(uint *)(puVar1 + 0x29c));
  }
  return;
}

