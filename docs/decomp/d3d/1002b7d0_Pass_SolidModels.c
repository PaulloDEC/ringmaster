// Pass_SolidModels @ 1002b7d0
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980

void Pass_SolidModels(void)

{
  undefined *puVar1;
  undefined4 *puVar2;
  code *pcVar3;
  
  if (cv_DrawModels != 0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
    pcVar3 = FUN_1000f920;
    puVar2 = &DAT_10166108;
    if (g_ReallyCloseActive == 1) {
      puVar1 = FUN_100374b0();
      VisList_ForEach(puVar1 + 0x178,(int)puVar2,pcVar3);
      return;
    }
    puVar1 = FUN_100374b0();
    VisList_ForEach(puVar1 + 0x138,(int)puVar2,pcVar3);
  }
  return;
}

