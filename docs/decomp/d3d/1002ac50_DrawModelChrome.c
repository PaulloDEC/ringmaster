// DrawModelChrome @ 1002ac50
// callees: FUN_10027310@10027310 FUN_10037ff3@10037ff3 FUN_10006710@10006710 FUN_1000a7e0@1000a7e0 OutputDebugStringA@EXTERNAL:00000006 FUN_1002afd0@1002afd0 FUN_10023f30@10023f30 FUN_1000ca50@1000ca50 FUN_1002b470@1002b470 DrawBlobShadow@10029f20

/* WARNING: Removing unreachable block (ram,0x1002ac93) */
/* WARNING: Removing unreachable block (ram,0x1002adeb) */

void __cdecl DrawModelChrome(float param_1)

{
  int iVar1;
  uint uVar2;
  undefined4 *puVar3;
  undefined4 *puVar4;
  char cVar5;
  float *unaff_EBX;
  float *unaff_ESI;
  float *unaff_EDI;
  ulong auStackY_324 [128];
  int iVar6;
  float *pfVar7;
  ulong *puVar8;
  float *in_stack_fffffef8;
  float *in_stack_fffffefc;
  float in_stack_ffffff00;
  float in_stack_ffffff04;
  float in_stack_ffffff08;
  float in_stack_ffffff0c;
  float in_stack_ffffff10;
  float in_stack_ffffff14;
  float in_stack_ffffff18;
  float in_stack_ffffff1c;
  float in_stack_ffffff20;
  float in_stack_ffffff24;
  float in_stack_ffffff28;
  float in_stack_ffffff2c;
  float in_stack_ffffff30;
  float in_stack_ffffff34;
  float in_stack_ffffff38;
  float in_stack_ffffff3c;
  float in_stack_ffffff40;
  float in_stack_ffffff44;
  float in_stack_ffffff48;
  float in_stack_ffffff4c;
  float in_stack_ffffff50;
  int *in_stack_ffffff54;
  undefined4 in_stack_ffffff58;
  undefined4 in_stack_ffffff5c;
  
  uVar2 = DAT_10167228;
  cVar5 = (char)DAT_10167228;
  if ((cv_EnvMapAll == 0) || (iVar6 = *(int *)(g_RenderStruct + 0x100), iVar6 == 0)) {
    if (DAT_1011fae8 == 0) {
      puVar8 = auStackY_324 + 0x87;
      pfVar7 = DAT_1011f97c;
      FUN_1002b470();
      FUN_10006710(in_stack_fffffef8,0,cv_CoolFog,pfVar7,(float)puVar8,(float)unaff_ESI,unaff_EBX,
                   (float)in_stack_fffffef8,(float)in_stack_fffffefc,in_stack_ffffff00,
                   (int)in_stack_ffffff04,in_stack_ffffff08);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FILLMODE,DAT_1016a184);
    }
    else {
      iVar6 = *(int *)(DAT_1011f930 + 0x19c);
      if (iVar6 == 0) {
        FUN_1000ca50(*(int *)(g_RenderStruct + 0x100),DAT_10167228);
      }
      else if ((*(int *)(iVar6 + 0x10) == 0) ||
              (puVar4 = (undefined4 *)FUN_10027310(*(int *)(iVar6 + 0x10),cVar5),
              puVar4 == (undefined4 *)0x0)) {
        iVar1 = *(int *)(iVar6 + 0x10);
        if (iVar1 == 0) {
          puVar4 = FUN_10023f30(iVar6,uVar2,0);
          if (puVar4 != (undefined4 *)0x0) {
            FUN_1000a7e0(puVar4);
          }
        }
        else {
          puVar4 = FUN_10023f30(iVar6,uVar2,1);
          if (puVar4 != (undefined4 *)0x0) {
            puVar4[0x12] = *(undefined4 *)(iVar1 + 0x48);
            *(undefined4 **)(iVar1 + 0x48) = puVar4;
            FUN_1000a7e0(puVar4);
          }
        }
      }
      else if (puVar4 != (undefined4 *)(&DAT_10167394)[uVar2]) {
        FUN_1000a7e0(puVar4);
      }
      FUN_10006710((float *)0x0,1,0.0,unaff_EDI,(float)unaff_ESI,(float)unaff_EBX,in_stack_fffffef8,
                   (float)in_stack_fffffefc,in_stack_ffffff00,in_stack_ffffff04,
                   (int)in_stack_ffffff08,in_stack_ffffff0c);
      if ((*(byte *)(DAT_1011f930 + 0x2c) & 0x40) == 0) {
        (*g_D3DDevice->lpVtbl->GetRenderState)
                  (g_D3DDevice,D3DRS_ALPHABLENDENABLE,auStackY_324 + 0x88);
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
        puVar8 = auStackY_324 + 0x87;
        pfVar7 = DAT_1011f97c;
        FUN_1002b470();
        FUN_10006710((float *)0x0,0,cv_CoolFog,pfVar7,(float)puVar8,(float)unaff_ESI,unaff_EBX,
                     (float)in_stack_fffffef8,(float)in_stack_fffffefc,in_stack_ffffff00,
                     (int)in_stack_ffffff04,in_stack_ffffff08);
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FILLMODE,DAT_1016a184);
        (*g_D3DDevice->lpVtbl->SetRenderState)
                  (g_D3DDevice,D3DRS_ALPHABLENDENABLE,(ulong)in_stack_fffffefc);
      }
    }
    goto LAB_1002af78;
  }
  iVar1 = *(int *)(DAT_1011f930 + 0x19c);
  if (iVar1 == 0) {
    if (iVar6 == 0) {
      FUN_10037ff3((undefined1 *)(auStackY_324 + 0x89),(byte *)s_Bad_Texture___p_100440d0,0);
      OutputDebugStringA((LPCSTR)(auStackY_324 + 0x89));
      FUN_10006710((float *)0x0,1,0.0,unaff_ESI,(float)unaff_EBX,(float)in_stack_fffffef8,
                   in_stack_fffffefc,in_stack_ffffff00,in_stack_ffffff04,in_stack_ffffff08,
                   (int)in_stack_ffffff0c,in_stack_ffffff10);
      goto LAB_1002af78;
    }
    puVar4 = *(undefined4 **)(iVar6 + 0x10);
    if (puVar4 != (undefined4 *)0x0) {
      puVar3 = puVar4;
      do {
        if (*(char *)((int)puVar3 + 0x41) == cVar5) {
          if (puVar3 != (undefined4 *)0x0) {
            if (puVar3 != (undefined4 *)(&DAT_10167394)[DAT_10167228]) goto LAB_1002ada4;
            goto LAB_1002adad;
          }
          break;
        }
        puVar3 = (undefined4 *)puVar3[0x12];
      } while (puVar3 != (undefined4 *)0x0);
      if (puVar4 != (undefined4 *)0x0) goto LAB_1002ad6e;
    }
    puVar3 = FUN_10023f30(iVar6,DAT_10167228,0);
joined_r0x1002ada2:
    if (puVar3 != (undefined4 *)0x0) {
LAB_1002ada4:
      FUN_1000a7e0(puVar3);
    }
  }
  else {
    puVar4 = *(undefined4 **)(iVar1 + 0x10);
    if (puVar4 == (undefined4 *)0x0) {
LAB_1002acfd:
      puVar3 = FUN_10023f30(iVar1,DAT_10167228,0);
      goto joined_r0x1002ada2;
    }
    puVar3 = puVar4;
    do {
      if (*(char *)((int)puVar3 + 0x41) == cVar5) {
        if (puVar3 != (undefined4 *)0x0) {
          if (puVar3 != (undefined4 *)(&DAT_10167394)[DAT_10167228]) goto LAB_1002ada4;
          goto LAB_1002adad;
        }
        break;
      }
      puVar3 = (undefined4 *)puVar3[0x12];
    } while (puVar3 != (undefined4 *)0x0);
    if (puVar4 == (undefined4 *)0x0) goto LAB_1002acfd;
    iVar6 = iVar1;
LAB_1002ad6e:
    puVar3 = FUN_10023f30(iVar6,DAT_10167228,1);
    if (puVar3 != (undefined4 *)0x0) {
      puVar3[0x12] = puVar4[0x12];
      puVar4[0x12] = puVar3;
      goto LAB_1002ada4;
    }
  }
LAB_1002adad:
  FUN_10006710((float *)0x0,1,0.0,unaff_ESI,(float)unaff_EBX,(float)in_stack_fffffef8,
               in_stack_fffffefc,in_stack_ffffff00,in_stack_ffffff04,in_stack_ffffff08,
               (int)in_stack_ffffff0c,in_stack_ffffff10);
LAB_1002af78:
  if ((DAT_10044120 & 2) != 0) {
    DrawBlobShadow(param_1,(float)in_stack_fffffef8,(float)in_stack_fffffefc,in_stack_ffffff00,
                   in_stack_ffffff04,in_stack_ffffff08,in_stack_ffffff0c,in_stack_ffffff10,
                   in_stack_ffffff14,in_stack_ffffff18,in_stack_ffffff1c,in_stack_ffffff20,
                   in_stack_ffffff24,in_stack_ffffff28,in_stack_ffffff2c,in_stack_ffffff30,
                   in_stack_ffffff34,in_stack_ffffff38,in_stack_ffffff3c,in_stack_ffffff40,
                   in_stack_ffffff44,in_stack_ffffff48,in_stack_ffffff4c,in_stack_ffffff50,
                   in_stack_ffffff54,in_stack_ffffff58,in_stack_ffffff5c);
  }
  if (cv_ModelBoxes != 0) {
    FUN_1002afd0();
  }
  if (((DAT_10044120 & 0x40) != 0) && (cv_ReallyClose != 0)) {
    DAT_10166190 = 0x40e00000;
  }
  return;
}

