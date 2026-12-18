// TranslucentWM_Walk @ 10030db0
// callees: FUN_10038050@10038050 FUN_1000a7e0@1000a7e0 OutputDebugStringA@EXTERNAL:00000006 FUN_100374b0@100374b0 FUN_1001e6a0@1001e6a0 FUN_1001bc80@1001bc80 FUN_10023f30@10023f30 FUN_10027310@10027310 FUN_1000a8d0@1000a8d0 FUN_10037ff3@10037ff3

/* WARNING: Removing unreachable block (ram,0x10030f80) */

void __cdecl TranslucentWM_Walk(uint param_1,undefined1 *param_2,CHAR param_3)

{
  byte bVar1;
  ushort uVar2;
  int *piVar3;
  int iVar4;
  float fVar5;
  undefined4 uVar6;
  undefined *puVar7;
  undefined4 *puVar8;
  int iVar9;
  undefined4 *puVar10;
  float *pfVar11;
  int *piVar12;
  uint uVar13;
  uint uVar14;
  undefined1 unaff_retaddr;
  undefined4 *puVar15;
  undefined1 uStack0000010c;
  undefined4 uStack00000114;
  int in_stack_00001610;
  byte *in_stack_00001614;
  undefined4 in_stack_00001618;
  undefined4 auStack_7ffffffc [536870900];
  
  uVar6 = in_stack_00001618;
  FUN_10038050(unaff_retaddr);
  DAT_101665ec = uVar6;
  puVar8 = (undefined4 *)((int)register0x00000010 + 0x60c);
  puVar15 = puVar8;
  do {
    bVar1 = *in_stack_00001614;
    while ((bVar1 & 3) != 0) {
      if (puVar8 == (undefined4 *)((int)register0x00000010 + 0x60c)) {
        return;
      }
      in_stack_00001614 = (byte *)puVar8[-1];
      puVar8 = puVar8 + -1;
      puVar15 = puVar8;
      bVar1 = *in_stack_00001614;
    }
    piVar3 = *(int **)(in_stack_00001614 + 4);
    if ((piVar3 != (int *)0x0) && ((*(byte *)(piVar3[5] + 0x4c) & 4) == 0)) {
      if ((DAT_10167220 == 0) || (*(short *)(piVar3[5] + 0x58) == 0x7fff)) {
        if (cv_FixTJunc == 0) {
          piVar12 = piVar3 + 0x12;
          uVar2 = *(ushort *)(piVar3 + 0x11);
        }
        else {
          uVar2 = *(ushort *)((int)piVar3 + 0x46);
          piVar12 = piVar3 + (*(ushort *)(piVar3 + 0x11) + 3) * 6;
        }
        param_1 = (uint)uVar2;
        if (param_1 != 0) {
          puVar8 = &uStack00000114;
          uVar14 = param_1;
          do {
            puVar10 = (undefined4 *)*piVar12;
            puVar8[-2] = *puVar10;
            puVar8[-1] = puVar10[1];
            *puVar8 = puVar10[2];
            *(undefined1 *)((int)puVar8 + 10) = (&LightScaleTabR)[*(byte *)((int)piVar12 + 0x16)];
            *(undefined1 *)((int)puVar8 + 9) = (&LightScaleTabG)[*(byte *)((int)piVar12 + 0x15)];
            uVar14 = uVar14 - 1;
            *(undefined1 *)(puVar8 + 2) = (&LightScaleTabB)[*(byte *)(piVar12 + 5)];
            *(undefined1 *)((int)puVar8 + 0xb) = TransWM_VertexAlpha;
            iVar9 = piVar12[2];
            puVar8[4] = piVar12[1];
            puVar8[5] = iVar9;
            puVar8 = puVar8 + 8;
            piVar12 = piVar12 + 6;
          } while (uVar14 != 0);
          puVar8 = puVar15;
        }
        param_2 = &uStack0000010c;
        FUN_1000a8d0((int)piVar3,(int)&uStack0000010c);
        DAT_101665ec = 0x3f;
        iVar9 = FUN_1001e6a0((int *)&param_2,(int *)&param_1,0x10166108);
        uVar14 = DAT_10167228;
        if (iVar9 != 0) {
          iVar9 = *(int *)(piVar3[5] + 0x44);
          if (iVar9 == 0) {
            if ((&DAT_10167394)[DAT_10167228] != 0) {
              (*g_D3DDevice->lpVtbl->SetTexture)(g_D3DDevice,0,(void *)0x0);
              (&DAT_10167394)[DAT_10167228] = 0;
            }
          }
          else if ((*(int *)(iVar9 + 0x10) == 0) ||
                  (puVar10 = (undefined4 *)FUN_10027310(*(int *)(iVar9 + 0x10),(char)DAT_10167228),
                  puVar10 == (undefined4 *)0x0)) {
            puVar8 = puVar15;
            iVar4 = *(int *)(iVar9 + 0x10);
            if (iVar4 == 0) {
              puVar10 = FUN_10023f30(iVar9,uVar14,0);
              if (puVar10 == (undefined4 *)0x0) goto LAB_1003102b;
              puVar15 = puVar8;
              FUN_1000a7e0(puVar10);
            }
            else {
              puVar10 = FUN_10023f30(iVar9,uVar14,1);
              if (puVar10 == (undefined4 *)0x0) {
LAB_1003102b:
                puVar15 = puVar8;
                FUN_1001bc80(piVar3);
                goto LAB_100310b8;
              }
              puVar10[0x12] = *(undefined4 *)(iVar4 + 0x48);
              *(undefined4 **)(iVar4 + 0x48) = puVar10;
              puVar15 = puVar8;
              FUN_1000a7e0(puVar10);
            }
          }
          else if (puVar10 != (undefined4 *)(&DAT_10167394)[uVar14]) {
            FUN_1000a7e0(puVar10);
          }
          if (param_1 != 0) {
            pfVar11 = (float *)(param_2 + 0x1c);
            uVar14 = param_1;
            do {
              fVar5 = *pfVar11 * DAT_101673c4;
              uVar14 = uVar14 - 1;
              pfVar11[-1] = pfVar11[-1] * DAT_101673c0;
              *pfVar11 = fVar5;
              pfVar11 = pfVar11 + 8;
            } while (uVar14 != 0);
          }
          (*g_D3DDevice->lpVtbl->DrawPrimitive)
                    (g_D3DDevice,D3DPT_TRIANGLEFAN,0x1c4,param_2,param_1,0x1c);
        }
      }
      else {
        puVar7 = FUN_100374b0();
        uVar14 = *(uint *)(puVar7 + 0x134);
        if (uVar14 < 0x20) {
          uVar13 = 0;
          if (uVar14 != 0) {
            puVar10 = (undefined4 *)(puVar7 + 0x34);
            do {
              if ((int *)*puVar10 == piVar3) goto LAB_100310b8;
              uVar13 = uVar13 + 1;
              puVar10 = puVar10 + 2;
            } while (uVar13 < uVar14);
          }
          *(int **)(puVar7 + uVar14 * 8 + 0x34) = piVar3;
          *(int *)(puVar7 + uVar14 * 8 + 0x38) = in_stack_00001610 + 0x144;
          *(int *)(puVar7 + 0x134) = *(int *)(puVar7 + 0x134) + 1;
        }
      }
    }
LAB_100310b8:
    if ((**(byte **)(in_stack_00001614 + 0x2c) & 3) == 0) {
      *puVar8 = *(byte **)(in_stack_00001614 + 0x2c);
      puVar8 = puVar8 + 1;
      puVar15 = puVar8;
    }
    in_stack_00001614 = *(byte **)(in_stack_00001614 + 0x30);
  } while( true );
}

