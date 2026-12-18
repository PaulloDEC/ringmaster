// DrawBlobShadow @ 10029f20
// callees: FUN_10038050@10038050 FUN_100165b0@100165b0 FUN_1000d5c0@1000d5c0 FUN_10023f30@10023f30 FUN_1000dbd0@1000dbd0 FUN_1000db70@1000db70 FUN_10037ff3@10037ff3 __ftol@10037fcc FUN_1000a7e0@1000a7e0 CastDown@10011290 LightGrid_Sample@10010af0 OutputDebugStringA@EXTERNAL:00000006 FUN_1000c480@1000c480 FUN_100314c0@100314c0 FUN_10010a30@10010a30 FUN_10004170@10004170 FUN_1000b740@1000b740

/* WARNING: Removing unreachable block (ram,0x1002a00b) */

void __cdecl
DrawBlobShadow(float param_1,float param_2,float param_3,float param_4,float param_5,float param_6,
              float param_7,float param_8,float param_9,float param_10,float param_11,float param_12
              ,float param_13,float param_14,float param_15,float param_16,float param_17,
              float param_18,float param_19,float param_20,float param_21,float param_22,
              float param_23,float param_24,int *param_25,float param_26,float param_27)

{
  float fVar1;
  int iVar2;
  undefined4 *puVar3;
  float *pfVar4;
  float *pfVar5;
  float fVar6;
  uint uVar7;
  undefined4 *puVar8;
  int iVar9;
  uint *puVar10;
  float *pfVar11;
  float *pfVar12;
  float fVar13;
  float fVar14;
  float *pfVar15;
  float fVar16;
  float10 fVar17;
  longlong lVar18;
  undefined1 unaff_retaddr;
  float in_stack_00000070;
  float in_stack_00000074;
  float fStack00000078;
  float in_stack_0000007c;
  float in_stack_00000080;
  float fStack00000084;
  float in_stack_00000088;
  float in_stack_0000008c;
  float fStack00000090;
  float in_stack_00000094;
  float in_stack_00000098;
  float in_stack_0000009c;
  int *piStack000000a0;
  float in_stack_000000a4;
  float in_stack_000000a8;
  float in_stack_000000ac;
  float fStack000000b0;
  float in_stack_000000b4;
  float in_stack_000000b8;
  float in_stack_000000bc;
  float in_stack_000000c0;
  float fStack000000c4;
  float fStack000000c8;
  float fStack000000cc;
  ulong uStack000000d0;
  float fStack000000d4;
  ulong uStack000000d8;
  ulong uStack000000dc;
  ulong uStack000000e0;
  undefined1 uStack000000e4;
  float fStack000000e8;
  float fStack000000ec;
  undefined4 uStack000000f0;
  float fStack000000f4;
  float fStack000000f8;
  float fStack000000fc;
  undefined4 uStack00000100;
  float fStack00000104;
  float fStack00000108;
  float fStack0000010c;
  undefined4 uStack00000110;
  undefined4 uStack00000114;
  undefined4 uStack00000118;
  undefined4 uStack0000011c;
  undefined4 uStack00000120;
  float fStack00000124;
  float fStack00000134;
  undefined1 uStack00000138;
  float fStack0000013c;
  undefined1 uStack00000144;
  undefined1 uStack00000148;
  undefined1 uStack0000014c;
  undefined1 uStack00000150;
  uint uStack000001b4;
  float afStack_7ffffffc [536870899];
  
  FUN_10038050(unaff_retaddr);
  if (DAT_10167204 == 0) {
    return;
  }
  if (DAT_101666ec == 0) {
    return;
  }
  if (1000.0 <= DAT_1011f97c) {
    fVar6 = 1000.0;
  }
  else {
    fVar6 = DAT_1011f97c;
  }
  param_7 = (1000.0 - fVar6) * 0.25500003;
  if (110.0 <= param_7) {
    param_7 = 110.0;
  }
  if (254.4 <= param_7) {
    return;
  }
  param_19 = 0.0;
  iVar2 = CastDown((undefined4 *)(DAT_1011f930 + 0x40),&fStack00000124,&DAT_1016a168,&param_19,
                   &param_24);
  fStack000000d4 = DAT_101665ec;
  if (iVar2 == 0) {
    return;
  }
  DAT_101665ec = 8.82818e-44;
  if (g_EnvMapTexture == 0) {
    DAT_101665ec = 8.82818e-44;
    return;
  }
  puVar8 = *(undefined4 **)(g_EnvMapTexture + 0x10);
  if (puVar8 == (undefined4 *)0x0) {
LAB_1002a07f:
    puVar3 = FUN_10023f30(g_EnvMapTexture,DAT_10167228,0);
    if (puVar3 == (undefined4 *)0x0) {
      return;
    }
  }
  else {
    puVar3 = puVar8;
    do {
      if (*(char *)((int)puVar3 + 0x41) == (char)DAT_10167228) {
        if (puVar3 != (undefined4 *)0x0) {
          if (puVar3 != (undefined4 *)(&DAT_10167394)[DAT_10167228]) goto LAB_1002a092;
          goto LAB_1002a09b;
        }
        break;
      }
      puVar3 = (undefined4 *)puVar3[0x12];
    } while (puVar3 != (undefined4 *)0x0);
    if (puVar8 == (undefined4 *)0x0) goto LAB_1002a07f;
    puVar3 = FUN_10023f30(g_EnvMapTexture,DAT_10167228,1);
    if (puVar3 == (undefined4 *)0x0) {
      return;
    }
    puVar3[0x12] = puVar8[0x12];
    puVar8[0x12] = puVar3;
  }
LAB_1002a092:
  FUN_1000a7e0(puVar3);
LAB_1002a09b:
  if (cv_FogEnable != 0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,0);
  }
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,&uStack000000e0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,&uStack000000d8);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,&uStack000000d0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,&uStack000000dc);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
  param_25 = (int *)((float)param_25 + 0.1);
  param_10 = (float)*(ushort *)(*(int *)((&DAT_10167394)[DAT_10167228] + 0x18) + 0x28);
  fVar6 = (float)*(ushort *)(*(int *)((&DAT_10167394)[DAT_10167228] + 0x18) + 0x2a);
  FUN_100165b0(&param_24,(int)&param_17);
  param_18 = param_10 * DAT_101673c0;
  param_15 = 0.0;
  param_8 = 0.0;
  fVar16 = fVar6 * DAT_101673c4;
  FUN_100314c0(&fStack00000124,(float *)&DAT_1016a178,&param_27,&fStack00000078,&param_21);
  fStack000000e8 = fStack00000078;
  _uStack000000e4 = param_27;
  fStack000000f8 = in_stack_0000007c;
  fVar13 = param_23 + in_stack_0000007c + param_27 + 1.0;
  fStack000000ec = param_21;
  fStack00000108 = in_stack_00000080;
  fStack000000f4 = in_stack_00000070;
  fStack000000fc = param_22;
  uStack000000f0 = 0;
  uStack00000100 = 0;
  fStack00000104 = in_stack_00000074;
  fStack0000010c = param_23;
  uStack00000110 = 0;
  uStack00000114 = 0;
  uStack00000118 = 0;
  uStack0000011c = 0;
  uStack00000120 = 0x3f800000;
  if (1e-05 <= fVar13) {
    fVar13 = SQRT(fVar13);
    param_14 = fVar13 * 0.5;
    fVar13 = 0.5 / fVar13;
    param_11 = (in_stack_00000080 - param_22) * fVar13;
    param_12 = (param_21 - in_stack_00000074) * fVar13;
    param_13 = (in_stack_00000070 - fStack00000078) * fVar13;
  }
  else {
    uVar7 = (uint)(param_27 < in_stack_0000007c);
    if (*(float *)(&uStack000000e4 + uVar7 * 0x14) < param_23) {
      uVar7 = 2;
    }
    iVar2 = *(int *)(&DAT_10046028 + uVar7 * 4);
    iVar9 = *(int *)(&DAT_10046028 + iVar2 * 4);
    fVar13 = SQRT((*(float *)(&uStack000000e4 + uVar7 * 0x14) -
                  (*(float *)(&uStack000000e4 + iVar9 * 0x14) +
                  *(float *)(&uStack000000e4 + iVar2 * 0x14))) + 1.0);
    (&param_11)[uVar7] = fVar13 * 0.5;
    fVar13 = 0.5 / fVar13;
    param_14 = (*(float *)(&uStack000000e4 + (iVar2 + iVar9 * 4) * 4) -
               *(float *)(&uStack000000e4 + (iVar9 + iVar2 * 4) * 4)) * fVar13;
    (&param_11)[iVar2] =
         (*(float *)(&uStack000000e4 + (uVar7 + iVar2 * 4) * 4) +
         *(float *)(&uStack000000e4 + (iVar2 + uVar7 * 4) * 4)) * fVar13;
    (&param_11)[iVar9] =
         (*(float *)(&uStack000000e4 + (uVar7 + iVar9 * 4) * 4) +
         *(float *)(&uStack000000e4 + (iVar9 + uVar7 * 4) * 4)) * fVar13;
  }
  param_2 = (*(float *)(DAT_1011f930 + 0xd0) - *(float *)(DAT_1011f930 + 0xc4)) / (param_10 * 1.5);
  if ((100000.0 < param_11) || (param_11 < -100000.0)) {
    param_11 = 0.0;
  }
  if ((100000.0 < param_12) || (param_12 < -100000.0)) {
    param_12 = 0.0;
  }
  if ((100000.0 < param_13) || (param_13 < -100000.0)) {
    param_13 = 0.0;
  }
  if ((100000.0 < param_14) || (param_14 < -100000.0)) {
    param_14 = 1.0;
  }
  FUN_1000b740(&param_11,&fStack00000084);
  fStack00000084 = fStack00000084 * param_2;
  fStack00000090 = param_24;
  piStack000000a0 = param_25;
  in_stack_00000094 = in_stack_00000094 * param_2;
  fStack000000b0 = param_26;
  in_stack_000000a4 = in_stack_000000a4 * param_2;
  fStack000000c4 = 0.0;
  fStack000000c8 = 0.0;
  fStack000000cc = -1.0;
  in_stack_00000088 = in_stack_00000088 * param_2;
  in_stack_00000098 = in_stack_00000098 * param_2;
  in_stack_000000a8 = in_stack_000000a8 * param_2;
  in_stack_0000008c = in_stack_0000008c * param_2;
  in_stack_0000009c = in_stack_0000009c * param_2;
  in_stack_000000ac = in_stack_000000ac * param_2;
  FUN_10010a30(&param_2,&fStack00000084,&fStack000000c4);
  fStack000000c4 = param_2;
  fStack000000cc = param_4;
  fStack000000c8 = param_3;
  LightGrid_Sample(DAT_101666ec + 0x30,&param_24,(undefined1 *)&param_20);
  param_6 = (float)CONCAT31(CONCAT21(CONCAT11(param_6._3_1_,param_20._2_1_),
                                     (char)((uint)param_20 >> 8)),SUB41(param_20,0));
  lVar18 = __ftol();
  iVar2 = DAT_10046034 * 0x20;
  param_6 = (float)CONCAT13((char)lVar18,param_6._0_3_);
  *(float *)((int)&fStack00000134 + iVar2) = -param_10;
  *(float *)(&uStack00000138 + iVar2) = fVar6;
  *(undefined4 *)((int)&fStack0000013c + iVar2) = 0;
  *(float *)(&uStack0000014c + iVar2) = param_15;
  *(float *)(&uStack00000150 + iVar2) = param_8;
  *(float *)(&uStack00000144 + iVar2) = param_6;
  *(float *)(&uStack00000148 + iVar2) = param_17;
  iVar2 = DAT_10046038 * 0x20;
  fVar13 = -fVar6;
  *(float *)((int)&fStack00000134 + iVar2) = param_10;
  *(float *)(&uStack00000138 + iVar2) = fVar6;
  *(float *)(&uStack0000014c + iVar2) = param_18;
  *(undefined4 *)((int)&fStack0000013c + iVar2) = 0;
  *(float *)(&uStack00000150 + iVar2) = param_8;
  *(float *)(&uStack00000144 + iVar2) = param_6;
  *(float *)(&uStack00000148 + iVar2) = param_17;
  iVar2 = DAT_1004603c * 0x20;
  *(float *)(&uStack00000138 + iVar2) = fVar13;
  *(float *)((int)&fStack00000134 + iVar2) = param_10;
  *(float *)(&uStack0000014c + iVar2) = param_18;
  *(undefined4 *)((int)&fStack0000013c + iVar2) = 0;
  *(float *)(&uStack00000150 + iVar2) = fVar16;
  *(float *)(&uStack00000144 + iVar2) = param_6;
  *(float *)(&uStack00000148 + iVar2) = param_17;
  iVar2 = DAT_10046040 * 0x20;
  *(float *)((int)&fStack00000134 + iVar2) = -param_10;
  *(float *)(&uStack00000138 + iVar2) = fVar13;
  *(float *)(&uStack0000014c + iVar2) = param_15;
  *(undefined4 *)((int)&fStack0000013c + iVar2) = 0;
  *(float *)(&uStack00000150 + iVar2) = fVar16;
  *(float *)(&uStack00000144 + iVar2) = param_6;
  *(float *)(&uStack00000148 + iVar2) = param_17;
  iVar2 = 4;
  pfVar4 = &fStack0000013c;
  do {
    iVar2 = iVar2 + -1;
    fVar1 = 1.0 / (in_stack_000000b4 * pfVar4[-2] +
                   in_stack_000000b8 * pfVar4[-1] + in_stack_000000bc * *pfVar4 + in_stack_000000c0)
    ;
    fVar6 = pfVar4[-1];
    param_3 = (in_stack_00000094 * pfVar4[-2] +
               in_stack_00000098 * pfVar4[-1] + in_stack_0000009c * *pfVar4 + (float)piStack000000a0
              ) * fVar1;
    fVar16 = pfVar4[-1];
    pfVar4[-1] = param_3;
    param_4 = (in_stack_000000a4 * pfVar4[-2] +
               in_stack_000000a8 * fVar16 + in_stack_000000ac * *pfVar4 + fStack000000b0) * fVar1;
    pfVar4[-2] = (fStack00000084 * pfVar4[-2] +
                  in_stack_00000088 * fVar6 + in_stack_0000008c * *pfVar4 + fStack00000090) * fVar1;
    *pfVar4 = param_4;
    pfVar4 = pfVar4 + 8;
  } while (iVar2 != 0);
  param_16 = (float)&fStack00000134;
  param_9 = 5.60519e-45;
  param_8 = fVar13;
  if (param_19 != 0.0) {
    pfVar4 = (float *)((int)register0x00000010 + 0x2b4);
    if (DAT_101666ec == 0) goto LAB_1002abc9;
    param_15 = (float)((int)param_19 + 0x14);
    pfVar11 = *(float **)(*(int *)param_15 + 0x48);
    if ((DAT_1016653c * *pfVar11 + DAT_10166540 * pfVar11[1] + DAT_10166544 * pfVar11[2]) -
        pfVar11[3] <= 0.01) goto LAB_1002abc9;
    pfVar11 = &fStack00000134;
    param_6 = 5.60519e-45;
    param_7 = (float)((int)param_19 + 0x48);
    param_8 = (float)((int)param_19 + (*(ushort *)((int)param_19 + 0x44) + 3) * 0x18);
    if (param_7 != param_8) {
      param_1 = 1.79366e-43;
      puVar8 = (undefined4 *)((int)param_8 + -0x18);
      do {
        pfVar5 = *(float **)param_7;
        pfVar12 = (float *)*puVar8;
        fVar14 = 0.0;
        puVar10 = &uStack000001b4;
        pfVar15 = *(float **)(*(int *)param_15 + 0x48);
        fVar16 = (pfVar5[2] - pfVar12[2]) * pfVar15[1] - (pfVar5[1] - pfVar12[1]) * pfVar15[2];
        fVar1 = (*pfVar5 - *pfVar12) * pfVar15[2] - (pfVar5[2] - pfVar12[2]) * *pfVar15;
        DAT_10166608 = DAT_10166608 + 1;
        fVar6 = (pfVar5[1] - pfVar12[1]) * *pfVar15 - (*pfVar5 - *pfVar12) * pfVar15[1];
        fVar13 = 1.0 / SQRT(fVar16 * fVar16 + fVar1 * fVar1 + fVar6 * fVar6);
        param_2 = fVar13 * fVar16;
        param_3 = fVar13 * fVar1;
        param_4 = fVar13 * fVar6;
        param_5 = param_2 * *pfVar5 + param_3 * pfVar5[1] + param_4 * pfVar5[2];
        pfVar5 = pfVar11;
        if (pfVar11 == (float *)((int)param_1 + (int)pfVar11)) goto LAB_1002abc9;
        do {
          uVar7 = (uint)(0.0 < (param_2 * *pfVar5 + param_3 * pfVar5[1] + param_4 * pfVar5[2]) -
                               param_5);
          *puVar10 = uVar7;
          pfVar5 = pfVar5 + 8;
          fVar14 = (float)((int)fVar14 + uVar7);
          puVar10 = puVar10 + 1;
        } while (pfVar5 != (float *)((int)param_1 + (int)pfVar11));
        if (fVar14 == 0.0) goto LAB_1002abc9;
        if (fVar14 != param_6) {
          fVar6 = (float)((int)param_6 + -1);
          pfVar5 = pfVar11 + (int)fVar6 * 8;
          param_1 = 0.0;
          fVar13 = param_6;
          param_18 = (float)pfVar4;
          if (0 < (int)param_6) {
            do {
              iVar2 = *(int *)((int)&uStack000001b4 + (int)fVar6 * 4);
              if (iVar2 != 0) {
                pfVar12 = pfVar5;
                pfVar15 = pfVar4;
                for (iVar9 = 8; iVar9 != 0; iVar9 = iVar9 + -1) {
                  *pfVar15 = *pfVar12;
                  pfVar12 = pfVar12 + 1;
                  pfVar15 = pfVar15 + 1;
                }
                pfVar4 = pfVar4 + 8;
                fVar13 = param_6;
              }
              if (iVar2 != *(int *)((int)&uStack000001b4 + (int)param_1 * 4)) {
                fVar6 = (param_2 * *pfVar5 + param_3 * pfVar5[1] + param_4 * pfVar5[2]) - param_5;
                fVar6 = -(fVar6 / (((param_3 * pfVar11[1] +
                                    param_2 * *pfVar11 + param_4 * pfVar11[2]) - param_5) - fVar6));
                *pfVar4 = (*pfVar11 - *pfVar5) * fVar6 + *pfVar5;
                pfVar4[1] = (pfVar11[1] - pfVar5[1]) * fVar6 + pfVar5[1];
                pfVar4[2] = (pfVar11[2] - pfVar5[2]) * fVar6 + pfVar5[2];
                FUN_10004170((int)pfVar5,(int)pfVar11,(int)pfVar4,fVar6);
                pfVar4 = pfVar4 + 8;
              }
              fVar16 = (float)((int)param_1 + 1);
              pfVar5 = pfVar11;
              pfVar11 = pfVar11 + 8;
              fVar6 = param_1;
              param_1 = fVar16;
            } while ((int)fVar16 < (int)fVar13);
          }
          param_6 = (float)((int)pfVar4 - (int)param_18 >> 5);
          param_1 = (float)((int)param_6 * 0x20);
          pfVar4 = pfVar4 + (int)param_6 * 8;
          pfVar11 = (float *)param_18;
        }
        fVar6 = (float)((int)param_7 + 0x18);
        puVar8 = (undefined4 *)param_7;
        param_7 = fVar6;
      } while (fVar6 != param_8);
    }
    param_9 = param_6;
    param_16 = (float)pfVar11;
  }
  fVar6 = 100000.0;
  fVar13 = param_9;
  pfVar4 = (float *)param_16;
  if (DAT_101665ec == 0.0) {
    for (; fVar13 != 0.0; fVar13 = (float)((int)fVar13 + -1)) {
      fVar17 = (float10)FUN_1000c480((float *)&DAT_10166324,pfVar4);
      pfVar4[3] = (float)fVar17;
      if ((float10)1.0 / fVar17 < (float10)fVar6) {
        fVar6 = (float)((float10)1.0 / fVar17);
      }
      pfVar4 = pfVar4 + 8;
    }
  }
  else {
    for (; fVar13 != 0.0; fVar13 = (float)((int)fVar13 + -1)) {
      FUN_1000dbd0(pfVar4,0x10166108);
      pfVar4 = pfVar4 + 8;
    }
    iVar2 = FUN_1000d5c0(SUB41(DAT_101665ec,0),&param_16,(int *)&param_9);
    if (iVar2 == 0) goto LAB_1002abc9;
    if (param_9 != 0.0) {
      pfVar4 = (float *)((int)param_16 + 8);
      fVar13 = param_9;
      do {
        if (*pfVar4 < fVar6) {
          fVar6 = *pfVar4;
        }
        FUN_1000db70(pfVar4 + -2,0x10166108);
        pfVar4 = pfVar4 + 8;
        fVar13 = (float)((int)fVar13 + -1);
      } while (fVar13 != 0.0);
    }
  }
  (*g_D3DDevice->lpVtbl->DrawPrimitive)
            (g_D3DDevice,D3DPT_TRIANGLEFAN,0x1c4,(void *)param_16,(ulong)param_9,0x1c);
LAB_1002abc9:
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,uStack000000e0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,uStack000000d8);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,uStack000000d0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,uStack000000dc);
  if (cv_FogEnable != 0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,1);
  }
  DAT_101665ec = fStack000000d4;
  return;
}

