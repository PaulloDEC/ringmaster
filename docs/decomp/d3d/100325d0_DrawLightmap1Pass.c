// DrawLightmap1Pass @ 100325d0
// callees: FUN_100333a0@100333a0 FUN_1000a7e0@1000a7e0 FUN_1001bca0@1001bca0 FUN_10023f30@10023f30 FUN_100337e0@100337e0 FUN_1000ca50@1000ca50 FUN_10037f10@10037f10 FUN_1000a390@1000a390 FUN_10037ff3@10037ff3 FUN_10024280@10024280 OutputDebugStringA@EXTERNAL:00000006 FUN_10024f60@10024f60 FUN_10032940@10032940

/* WARNING: Removing unreachable block (ram,0x100327b2) */

void DrawLightmap1Pass(void)

{
  int *piVar1;
  int iVar2;
  undefined4 *puVar3;
  undefined1 uVar4;
  undefined3 extraout_var;
  uint uVar5;
  int *piVar6;
  undefined4 *puVar7;
  int *piVar8;
  int *piVar9;
  uint uVar10;
  undefined1 uStack00000000;
  ulong val;
  int *local_114;
  int *local_110;
  int *local_10c;
  code *local_108;
  
  local_10c = (int *)0x0;
  local_114 = (int *)0x0;
  local_108 = (code *)&LAB_10032ca0;
  if (g_WarbleWorldActive != 1) {
    local_108 = FUN_10032940;
  }
  piVar8 = DAT_10166fbc;
  if (DAT_10166fbc == (int *)0x0) {
    DAT_10166fbc = (int *)0x0;
    return;
  }
  do {
    uVar10 = 0;
    local_110 = (int *)piVar8[2];
    if ((int *)piVar8[1] == (int *)0x0) {
LAB_10032760:
      *(undefined4 *)(*piVar8 + 0x24) = 0;
      *piVar8 = (int)DAT_10167040;
      DAT_10167040 = piVar8;
    }
    else {
      uVar4 = FUN_10024f60(*(int *)(*(int *)(*(int *)piVar8[1] + 0x14) + 0x44),DAT_10167228);
      piVar9 = (int *)piVar8[1];
      if (CONCAT31(extraout_var,uVar4) == 0) {
        while (piVar1 = piVar9, piVar1 != (int *)0x0) {
          piVar9 = (int *)piVar1[5];
          if (((*(uint *)(*(int *)(*piVar1 + 0x14) + 0x4c) & 0x8000) == 0) ||
             (&uStack00000000 == (undefined1 *)0x113)) {
            DAT_101665ec = piVar1[4];
            (*local_108)(*piVar1);
          }
          else {
            piVar6 = (int *)FUN_10024280(0x10167008);
            if (piVar6 != (int *)0x0) {
              *piVar6 = *piVar1;
              piVar6[4] = piVar1[4];
              piVar6[5] = (int)local_114;
              local_114 = piVar6;
            }
          }
          *piVar1 = (int)DAT_10167020;
          DAT_10167020 = piVar1;
        }
        goto LAB_10032760;
      }
      if (piVar9 == (int *)0x0) {
LAB_100326e2:
        FUN_1001bca0((int *)piVar8[1]);
        goto LAB_10032760;
      }
      do {
        piVar1 = (int *)piVar9[5];
        if (((*(uint *)(*(int *)(*piVar9 + 0x14) + 0x4c) & 0x8000) == 0) ||
           (&uStack00000000 == (undefined1 *)0x113)) {
          DAT_101665ec = piVar9[4];
          uVar5 = (*local_108)(*piVar9);
          uVar10 = uVar10 | uVar5;
        }
        else {
          piVar6 = DAT_10167020;
          if (((DAT_10167020 != (int *)0x0) ||
              (FUN_10037f10(0x10167008,DAT_10167010), piVar6 = DAT_10167020,
              DAT_10167020 != (int *)0x0)) && (DAT_10167020 = (int *)*piVar6, piVar6 != (int *)0x0))
          {
            uVar10 = uVar10 | 1;
            *piVar6 = *piVar9;
            piVar6[4] = piVar9[4];
            piVar6[5] = (int)local_114;
            local_114 = piVar6;
          }
        }
        piVar9 = piVar1;
      } while (piVar1 != (int *)0x0);
      if (uVar10 == 0) goto LAB_100326e2;
      piVar8[2] = (int)local_10c;
      *(undefined4 *)(*piVar8 + 0x24) = 0;
      local_10c = piVar8;
    }
    piVar8 = local_110;
  } while (local_110 != (int *)0x0);
  if (local_114 == (int *)0x0) goto LAB_10032865;
  if ((DAT_101660fc != (int *)0x0) && (iVar2 = *DAT_101660fc, iVar2 != 0)) {
    puVar3 = *(undefined4 **)(iVar2 + 0x10);
    if (puVar3 == (undefined4 *)0x0) {
LAB_10032815:
      puVar7 = FUN_10023f30(iVar2,DAT_10167224,0);
      if (puVar7 == (undefined4 *)0x0) goto LAB_1003282d;
    }
    else {
      puVar7 = puVar3;
      do {
        if (*(char *)((int)puVar7 + 0x41) == (char)DAT_10167224) {
          if (puVar7 != (undefined4 *)0x0) {
            if (puVar7 != (undefined4 *)(&DAT_10167394)[DAT_10167224]) goto LAB_10032824;
            goto LAB_1003282d;
          }
          break;
        }
        puVar7 = (undefined4 *)puVar7[0x12];
      } while (puVar7 != (undefined4 *)0x0);
      if (puVar3 == (undefined4 *)0x0) goto LAB_10032815;
      puVar7 = FUN_10023f30(iVar2,DAT_10167224,1);
      if (puVar7 == (undefined4 *)0x0) goto LAB_1003282d;
      puVar7[0x12] = puVar3[0x12];
      puVar3[0x12] = puVar7;
    }
LAB_10032824:
    FUN_1000a7e0(puVar7);
  }
LAB_1003282d:
  FUN_1000a390();
  do {
    piVar8 = local_114;
    DAT_101665ec = piVar8[4];
    local_114 = (int *)piVar8[5];
    FUN_100333a0(*piVar8);
    *piVar8 = (int)DAT_10167020;
    DAT_10167020 = piVar8;
  } while (local_114 != (int *)0x0);
LAB_10032865:
  piVar8 = local_10c;
  if (local_10c != (int *)0x0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
    val = 1;
    (*g_D3DDevice->lpVtbl->GetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,(ulong *)&local_110);
    (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,1);
    do {
      piVar9 = piVar8;
      piVar8 = (int *)piVar9[2];
      if (((int *)piVar9[1] != (int *)0x0) &&
         (iVar2 = *(int *)(*(int *)(*(int *)piVar9[1] + 0x14) + 0x44), iVar2 != 0)) {
        FUN_1000ca50(iVar2,DAT_10167228);
        FUN_100337e0((int *)piVar9[1],&LAB_10033160,1,(int *)0xffffffff);
      }
      *piVar9 = (int)DAT_10167040;
      DAT_10167040 = piVar9;
    } while (piVar8 != (int *)0x0);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,0);
    (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,val);
  }
  DAT_10166fbc = (int *)0x0;
  return;
}

