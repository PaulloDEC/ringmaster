// Pass_TranslucentModels @ 1002b840
// callees: FUN_100374b0@100374b0 FUN_1000f920@1000f920

void Pass_TranslucentModels(void)

{
  int iVar1;
  undefined *puVar2;
  int iVar3;
  int *piVar4;
  undefined4 *puVar5;
  uint uVar6;
  
  if (cv_DrawModels != 0) {
    if (g_ReallyCloseActive == 1) {
      puVar2 = FUN_100374b0();
      puVar5 = (undefined4 *)(puVar2 + 0x198);
    }
    else {
      puVar2 = FUN_100374b0();
      puVar5 = (undefined4 *)(puVar2 + 0x158);
    }
    if (puVar5[1] != 0) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
      piVar4 = (int *)*puVar5;
      uVar6 = 0;
      if (puVar5[1] != 0) {
        iVar3 = DAT_1016655c;
        do {
          iVar1 = *piVar4;
          if ((*(uint *)(iVar1 + 0x28) & 1) == 0) {
            if ((iVar3 == 0) || ((*(uint *)(iVar1 + 0x28) & 0x400) != 0)) {
LAB_1002b8d1:
              FUN_1000f920(&DAT_10166108,iVar1);
              iVar3 = DAT_1016655c;
            }
          }
          else if ((iVar3 == 0) || ((*(byte *)(iVar1 + 0x2c) & 8) == 0)) goto LAB_1002b8d1;
          uVar6 = uVar6 + 1;
          piVar4 = piVar4 + 1;
        } while (uVar6 < (uint)puVar5[1]);
      }
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
    }
  }
  return;
}

