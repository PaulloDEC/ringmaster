// SetupSceneView @ 100198c0
// callees: FUN_10016860@10016860 r_ReadConsoleVariables@1001ab80 __ftol@10037fcc FUN_1000b740@1000b740 FUN_10016b60@10016b60 FUN_10012f40@10012f40 FUN_1003813e@1003813e

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4 __cdecl SetupSceneView(int *param_1,uint param_2)

{
  int *piVar1;
  int iVar2;
  float *pfVar3;
  float fVar4;
  int *piVar5;
  byte *pbVar6;
  byte *pbVar7;
  int iVar8;
  undefined4 uVar9;
  undefined2 in_FPUControlWord;
  float10 fVar10;
  longlong lVar11;
  float local_7c [9];
  float local_58;
  float local_50;
  float local_4c;
  float local_48;
  float local_44;
  float local_40;
  float local_34;
  float local_30;
  float local_2c;
  float local_28;
  int local_24;
  float local_20;
  float local_1c;
  float local_18;
  float local_14;
  int local_10;
  float local_c;
  float local_8;
  
  piVar5 = param_1;
  local_8 = (float)(CONCAT22(in_FPUControlWord,local_8._0_2_) & 0xfcffffff);
  r_ReadConsoleVariables();
  DAT_101667d8 = DAT_101667d8 + 1;
  DAT_101660fc = g_RenderStruct + 0x104;
  DAT_101665f4 = param_2;
  g_SceneDesc = param_1;
  iVar8 = param_1[0xd];
  if (*param_1 == 1) {
    if (iVar8 == 0) {
      return 0;
    }
    DAT_101666ec = *(int *)(iVar8 + 8);
    DAT_101666f4 = *(int *)(DAT_101666ec + 8);
    DAT_1016671c = *(undefined2 *)(iVar8 + 0xc);
    _DAT_101665fc = iVar8;
    if (*(short *)(iVar8 + 0xc) == -1) {
      *(undefined2 *)(iVar8 + 0xc) = 1;
      FUN_10016860(*(int *)(DAT_101666ec + 8));
      param_2 = 0;
      if (*(int *)(DAT_101666ec + 0xa8) != 0) {
        do {
          FUN_10016860(**(int **)(*(int *)(DAT_101666ec + 0xa4) + param_2 * 4));
          param_2 = param_2 + 1;
        } while (param_2 < *(uint *)(DAT_101666ec + 0xa8));
      }
    }
    *(short *)(iVar8 + 0xc) = *(short *)(iVar8 + 0xc) + 1;
  }
  else {
    _DAT_101665fc = 0;
    DAT_101666ec = 0;
    DAT_101666f4 = 0;
  }
  iVar8 = DAT_101666ec;
  DAT_10166578 = (undefined2)param_1[0x1b];
  if ((cv_CoolFog != 0) && (DAT_100441b0 != 0)) {
    piVar1 = (int *)(DAT_101666ec + 0xc);
    local_30 = ((float)param_1[0x31] - *(float *)(DAT_101666ec + 0x24)) * 0.0025;
    local_2c = ((float)param_1[0x32] - *(float *)(DAT_101666ec + 0x28)) * 0.0025;
    local_28 = ((float)param_1[0x33] - *(float *)(DAT_101666ec + 0x2c)) * 0.0025;
    lVar11 = __ftol();
    local_24 = (int)lVar11;
    lVar11 = __ftol();
    local_20 = (float)lVar11;
    lVar11 = __ftol();
    fVar10 = FUN_1003813e((double)local_30);
    local_30 = (float)((float10)local_30 - fVar10);
    fVar10 = FUN_1003813e((double)local_2c);
    local_2c = (float)((float10)local_2c - fVar10);
    fVar10 = FUN_1003813e((double)local_28);
    iVar2 = *(int *)(iVar8 + 0x14);
    iVar8 = *(int *)(iVar8 + 0x20);
    fVar4 = 1.0 - local_2c;
    local_34 = (float)((float10)1.0 - ((float10)local_28 - fVar10));
    pbVar6 = (byte *)(iVar8 * (int)lVar11 + local_24 + iVar2 * (int)local_20 + *piVar1);
    local_58 = (float)pbVar6[iVar2 + 1];
    local_50 = (float)pbVar6[1];
    pbVar7 = pbVar6 + iVar8;
    local_4c = (float)pbVar7[iVar2];
    local_48 = (float)pbVar7[iVar2 + 1];
    local_44 = (float)*pbVar7;
    local_40 = (float)pbVar7[1];
    local_18 = (local_58 * local_2c + local_50 * fVar4) * local_30 +
               ((float)pbVar6[iVar2] * local_2c + (float)*pbVar6 * fVar4) * (1.0 - local_30);
    local_20 = local_4c * local_2c + local_44 * fVar4;
    lVar11 = __ftol();
    iVar8 = 0xff - (uint)(byte)lVar11;
    DAT_10166600 = (undefined1)((int)(iVar8 + (iVar8 >> 0x1f & 3U)) >> 2);
  }
  DAT_101665ec = 0x3f;
  _DAT_10166720 = param_1[0xe];
  _DAT_10166724 = param_1[0xf];
  _DAT_10166728 = param_1[0x10];
  _DAT_10166618 = param_1[0x11];
  _DAT_1016661c = param_1[0x12];
  _DAT_10166620 = param_1[0x13];
  g_LightScale = (float)param_1[0x14];
  DAT_10166584 = (float)param_1[0x15];
  _DAT_10166590 = g_LightScale * 255.0;
  DAT_10166588 = (float)param_1[0x16];
  _DAT_10166594 = DAT_10166584 * 255.0;
  _DAT_10166598 = DAT_10166588 * 255.0;
  DAT_10166638 = g_LightScale * 0.003921569;
  DAT_1016663c = DAT_10166584 * 0.003921569;
  DAT_10166640 = DAT_10166588 * 0.003921569;
  param_1._0_1_ = (undefined1)(int)ROUND(_DAT_10166590);
  DAT_10166614._2_1_ = param_1._0_1_;
  param_1._0_1_ = (undefined1)(int)ROUND(DAT_10166584 * 255.0);
  DAT_10166614._1_1_ = param_1._0_1_;
  param_1._0_1_ = (undefined1)(int)ROUND(DAT_10166588 * 255.0);
  DAT_10166614._0_1_ = param_1._0_1_;
  g_WarbleWorldActive = (uint)(cv_WarbleWorld != 0);
  DAT_10166614._3_1_ = 0xff;
  TransWM_VertexAlpha = 0xff;
  DAT_10166604 = 0;
  DAT_10166624 = 0;
  DAT_101660f4 = 0;
  DAT_101665e4 = 0;
  _DAT_10166718 = 0;
  DAT_10166648 = 0;
  DAT_10166608 = 0;
  DAT_1016660c = 0;
  DAT_10166630 = 0;
  DAT_101665e8 = 0;
  g_DynLightCount = 0;
  DAT_10166628 = 0;
  DAT_101665f8 = 0;
  DAT_10166714 = 0;
  _DAT_10166610 = 0;
  DAT_101665f0 = 0;
  DAT_101660f8 = 0;
  DAT_10166100 = 0;
  DAT_10166634 = 0;
  DAT_10166560 = 0;
  if (DAT_101666f4 == 0) {
    DAT_101660f0 = 0;
  }
  else if (cv_LockPVS == 0) {
    pbVar6 = *(byte **)(DAT_101666f4 + 0x44);
    DAT_101660f0 = 0;
    while ((*pbVar6 & 3) == 0) {
      if (*(int *)(pbVar6 + 0x10) != 0) {
        DAT_101660f0 = *(int *)(pbVar6 + 0x10);
      }
      pfVar3 = *(float **)(pbVar6 + 8);
      if (((float)piVar5[0x31] * *pfVar3 +
          pfVar3[1] * (float)piVar5[0x32] + pfVar3[2] * (float)piVar5[0x33]) - pfVar3[3] < -0.0001)
      {
        pbVar6 = *(byte **)(pbVar6 + 0x2c);
      }
      else {
        pbVar6 = *(byte **)(pbVar6 + 0x30);
      }
    }
  }
  iVar8 = piVar5[0x2d];
  local_10 = piVar5[0x30];
  local_14 = (float)piVar5[0x2f];
  local_1c = (float)piVar5[0x2e];
  iVar2 = piVar5[0x2c];
  local_8 = (float)piVar5[0x2b];
  local_c = (float)piVar5[0x2a];
  FUN_1000b740((float *)(piVar5 + 0x34),local_7c);
  FUN_10012f40(local_7c,piVar5[0x31],piVar5[0x32],piVar5[0x33]);
  uVar9 = FUN_10016b60((float *)&DAT_10166108,local_1c,local_14,0x40e00000,local_10,local_c,local_8,
                       (float)iVar2 - 0.1,(float)iVar8 - 0.1,local_7c);
  return uVar9;
}

