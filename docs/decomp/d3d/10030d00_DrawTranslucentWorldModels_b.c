// DrawTranslucentWorldModels_b @ 10030d00
// callees: TranslucentWM_Walk@10030db0 FUN_1000b040@1000b040

void DrawTranslucentWorldModels_b(int param_1,uint param_2)

{
  int iVar1;
  float *pfVar2;
  float *pfVar3;
  float *pfVar4;
  float *pfVar5;
  float afStack_80 [16];
  float afStack_40 [16];
  
  pfVar4 = (float *)(param_1 + 0x15c);
  pfVar2 = (float *)(param_1 + 0x21c);
  pfVar3 = pfVar4;
  pfVar5 = afStack_80;
  for (iVar1 = 0x10; iVar1 != 0; iVar1 = iVar1 + -1) {
    *pfVar5 = *pfVar3;
    pfVar3 = pfVar3 + 1;
    pfVar5 = pfVar5 + 1;
  }
  pfVar3 = pfVar2;
  pfVar5 = afStack_40;
  for (iVar1 = 0x10; iVar1 != 0; iVar1 = iVar1 + -1) {
    *pfVar5 = *pfVar3;
    pfVar3 = pfVar3 + 1;
    pfVar5 = pfVar5 + 1;
  }
  FUN_1000b040(pfVar4,afStack_80,(float *)(param_2 + 0x144));
  FUN_1000b040(pfVar2,(float *)(param_1 + 0x19c),pfVar4);
  TranslucentWM_Walk(param_2,*(undefined1 **)(*(int *)(*(int *)(param_2 + 0x140) + 4) + 0x44),'?');
  pfVar3 = afStack_80;
  for (iVar1 = 0x10; iVar1 != 0; iVar1 = iVar1 + -1) {
    *pfVar4 = *pfVar3;
    pfVar3 = pfVar3 + 1;
    pfVar4 = pfVar4 + 1;
  }
  pfVar4 = afStack_40;
  for (iVar1 = 0x10; iVar1 != 0; iVar1 = iVar1 + -1) {
    *pfVar2 = *pfVar4;
    pfVar4 = pfVar4 + 1;
    pfVar2 = pfVar2 + 1;
  }
  return;
}

