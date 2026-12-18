// ObjHandler_WorldModel @ 100305e0
// callees: DebugPrint@1001aab0 FUN_100374b0@100374b0 FUN_1000b040@1000b040

void ObjHandler_WorldModel(int param_1)

{
  undefined *puVar1;
  int *piVar2;
  int iVar3;
  int iVar4;
  float *pfVar5;
  undefined4 *puVar6;
  float *pfVar7;
  undefined4 *puVar8;
  float fStack_8c;
  float fStack_88;
  float fStack_84;
  float afStack_80 [16];
  undefined4 auStack_40 [16];
  
  if ((*(byte *)(param_1 + 0x2c) & 4) == 0) {
    puVar1 = FUN_100374b0();
    piVar2 = (int *)(puVar1 + 0x298);
    if (*(uint *)(puVar1 + 0x29c) < *(uint *)(puVar1 + 0x2ac)) {
      *(int *)(*piVar2 + *(uint *)(puVar1 + 0x29c) * 4) = param_1;
      *(int *)(puVar1 + 0x29c) = *(int *)(puVar1 + 0x29c) + 1;
      return;
    }
  }
  else {
    pfVar5 = (float *)&DAT_10166264;
    pfVar7 = afStack_80;
    for (iVar3 = 0x10; iVar3 != 0; iVar3 = iVar3 + -1) {
      *pfVar7 = *pfVar5;
      pfVar5 = pfVar5 + 1;
      pfVar7 = pfVar7 + 1;
    }
    puVar6 = &DAT_10166324;
    puVar8 = auStack_40;
    for (iVar3 = 0x10; iVar3 != 0; iVar3 = iVar3 + -1) {
      *puVar8 = *puVar6;
      puVar6 = puVar6 + 1;
      puVar8 = puVar8 + 1;
    }
    FUN_1000b040((float *)&DAT_10166264,afStack_80,(float *)(param_1 + 0x144));
    FUN_1000b040((float *)&DAT_10166324,(float *)&DAT_101662a4,(float *)&DAT_10166264);
    fStack_84 = 1.0 / (DAT_10166544 * *(float *)(param_1 + 0x1bc) +
                       DAT_10166540 * *(float *)(param_1 + 0x1b8) +
                       DAT_1016653c * *(float *)(param_1 + 0x1b4) + *(float *)(param_1 + 0x1c0));
    fStack_8c = (DAT_1016653c * *(float *)(param_1 + 0x184) +
                 DAT_10166544 * *(float *)(param_1 + 0x18c) +
                 DAT_10166540 * *(float *)(param_1 + 0x188) + *(float *)(param_1 + 400)) * fStack_84
    ;
    fStack_88 = (DAT_10166544 * *(float *)(param_1 + 0x19c) +
                 DAT_10166540 * *(float *)(param_1 + 0x198) +
                 DAT_1016653c * *(float *)(param_1 + 0x194) + *(float *)(param_1 + 0x1a0)) *
                fStack_84;
    fStack_84 = (DAT_10166544 * *(float *)(param_1 + 0x1ac) +
                 DAT_10166540 * *(float *)(param_1 + 0x1a8) +
                 DAT_1016653c * *(float *)(param_1 + 0x1a4) + *(float *)(param_1 + 0x1b0)) *
                fStack_84;
    iVar3 = func_0x100307d0(param_1,*(undefined4 *)(*(int *)(param_1 + 0x140) + 4),&fStack_8c,0x3f);
    pfVar5 = afStack_80;
    pfVar7 = (float *)&DAT_10166264;
    for (iVar4 = 0x10; iVar4 != 0; iVar4 = iVar4 + -1) {
      *pfVar7 = *pfVar5;
      pfVar5 = pfVar5 + 1;
      pfVar7 = pfVar7 + 1;
    }
    puVar6 = auStack_40;
    puVar8 = &DAT_10166324;
    for (iVar4 = 0x10; iVar4 != 0; iVar4 = iVar4 + -1) {
      *puVar8 = *puVar6;
      puVar6 = puVar6 + 1;
      puVar8 = puVar8 + 1;
    }
    if (iVar3 != 1) {
      return;
    }
    puVar1 = FUN_100374b0();
    piVar2 = (int *)(puVar1 + 0x298);
    if (*(uint *)(puVar1 + 0x29c) < *(uint *)(puVar1 + 0x2ac)) {
      *(int *)(*piVar2 + *(uint *)(puVar1 + 0x29c) * 4) = param_1;
      *(int *)(puVar1 + 0x29c) = *(int *)(puVar1 + 0x29c) + 1;
      return;
    }
  }
  DebugPrint(1,(byte *)s_Set___s__overflowed_10046008,piVar2[6]);
  return;
}

