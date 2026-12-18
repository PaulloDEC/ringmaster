// DrawLightmapPass2 @ 1000c6f0
// callees: FUN_1000ca50@1000ca50 FUN_1000cf60@1000cf60 FUN_1000cbc0@1000cbc0 FUN_1001bca0@1001bca0 FUN_10024f60@10024f60

void DrawLightmapPass2(void)

{
  int *piVar1;
  undefined1 uVar2;
  undefined3 extraout_var;
  int iVar3;
  int *piVar4;
  int *piVar5;
  int *piStack_8;
  ulong uStack_4;
  
  if (DAT_10166fbc != (int *)0x0) {
    (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLORARG1,2);
    (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLORARG2,1);
    (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,&uStack_4);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
    if (DAT_101667c0 == 1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,9);
    }
    else {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,1);
    }
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,3);
    piStack_8 = (int *)0x0;
    piVar4 = DAT_10166fbc;
    piVar5 = (int *)0x0;
    if (DAT_10166fbc != (int *)0x0) {
      do {
        piVar5 = (int *)piVar4[2];
        piVar1 = (int *)piVar4[1];
        if (cv_LightmapsOnly == 0) {
          if (piVar1 == (int *)0x0) goto LAB_1000c915;
          iVar3 = *(int *)(*(int *)(*piVar1 + 0x14) + 0x44);
          uVar2 = FUN_10024f60(iVar3,0);
          if (CONCAT31(extraout_var,uVar2) == 0) {
            FUN_1000ca50(iVar3,DAT_10167228);
            if ((((DAT_10167054 == 0) || (cv_DetailTextures == 0)) || (DAT_10167394 == 0)) ||
               ((*(int *)(iVar3 + 0x20) == 0 ||
                (iVar3 = FUN_1000ca50(*(int *)(iVar3 + 0x20),1), iVar3 == 0)))) {
              FUN_1000cbc0((int)piVar4,1);
            }
            else {
              (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,4);
              FUN_1000cf60((int)piVar4,1,(float *)(*(int *)(DAT_10167394 + 0x18) + 0x30));
              (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,1);
            }
            goto LAB_1000c915;
          }
          if (DAT_101667c0 == 1) {
            FUN_1000ca50(iVar3,DAT_10167228);
            if (((DAT_10167054 == 0) || (cv_DetailTextures == 0)) ||
               ((DAT_10167394 == 0 ||
                ((*(int *)(iVar3 + 0x20) == 0 ||
                 (iVar3 = FUN_1000ca50(*(int *)(iVar3 + 0x20),1), iVar3 == 0)))))) {
              FUN_1000cbc0((int)piVar4,0);
              goto LAB_1000c87a;
            }
            (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,4);
            FUN_1000cf60((int)piVar4,0,(float *)(*(int *)(DAT_10167394 + 0x18) + 0x30));
            (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,1);
            piVar4[2] = (int)piStack_8;
            piStack_8 = piVar4;
          }
          else {
LAB_1000c87a:
            piVar4[2] = (int)piStack_8;
            piStack_8 = piVar4;
          }
        }
        else {
          FUN_1001bca0(piVar1);
LAB_1000c915:
          *(undefined4 *)(*piVar4 + 0x24) = 0;
          *piVar4 = (int)DAT_10167040;
          DAT_10167040 = piVar4;
        }
        piVar4 = piVar5;
      } while (piVar5 != (int *)0x0);
      piVar5 = piStack_8;
    }
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
    if (DAT_101667c0 == 1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
    }
    while (piVar4 = piVar5, piVar4 != (int *)0x0) {
      piVar5 = (int *)piVar4[2];
      iVar3 = *(int *)(*(int *)(*(int *)piVar4[1] + 0x14) + 0x44);
      FUN_1000ca50(iVar3,DAT_10167228);
      if ((((DAT_10167054 == 0) || (cv_DetailTextures == 0)) || (DAT_10167394 == 0)) ||
         ((iVar3 = *(int *)(iVar3 + 0x20), iVar3 == 0 || (iVar3 = FUN_1000ca50(iVar3,1), iVar3 == 0)
          ))) {
        FUN_1000cbc0((int)piVar4,1);
      }
      else {
        (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,4);
        FUN_1000cf60((int)piVar4,1,(float *)(*(int *)(DAT_10167394 + 0x18) + 0x30));
        (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,1);
      }
      *(undefined4 *)(*piVar4 + 0x24) = 0;
      *piVar4 = (int)DAT_10167040;
      DAT_10167040 = piVar4;
    }
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,uStack_4);
    DAT_10166fbc = (int *)0x0;
    DAT_10166fdc = 0;
  }
  return;
}

