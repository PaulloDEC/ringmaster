// Pass_CanvasesSolid @ 100268d0
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980 CanvasDefaults_Opaque@10025a80

void Pass_CanvasesSolid(void)

{
  undefined *puVar1;
  undefined *this;
  
  if (cv_DrawCanvases != 0) {
    DAT_1016a15c = 0;
    CanvasDefaults_Opaque(0x1016a0d0);
    puVar1 = FUN_100374b0();
    this = puVar1 + 0x3d8;
    if (g_ReallyCloseActive != 1) {
      this = puVar1 + 0x418;
    }
    VisList_ForEach(this,0x10166108,DrawCanvas);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,DAT_1016a0d4);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,DAT_1016a0d8);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,DAT_1016a0dc);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,DAT_1016a0e0);
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,DAT_1016a0e4);
  }
  return;
}

