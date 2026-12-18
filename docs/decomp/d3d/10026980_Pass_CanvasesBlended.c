// Pass_CanvasesBlended @ 10026980
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980 CanvasDefaults_Blend@10025b50 FUN_10026a90@10026a90

void Pass_CanvasesBlended(void)

{
  undefined *puVar1;
  int *this;
  
  if (cv_DrawCanvases != 0) {
    puVar1 = FUN_100374b0();
    if (g_ReallyCloseActive == 1) {
      DAT_10166190 = 0x3c23d70a;
      DAT_101665ec = DAT_101665ec | 1;
      this = (int *)(puVar1 + 0x438);
    }
    else {
      this = (int *)(puVar1 + 0x3f8);
    }
    if (this[1] != 0) {
      DAT_1016a15c = 1;
      CanvasDefaults_Blend(0x1016a0d0);
      FUN_10026a90(this);
      VisList_ForEach(this,0x10166108,DrawCanvas);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,DAT_1016a0d4);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,DAT_1016a0d8);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,DAT_1016a0dc);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,DAT_1016a0e0);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,DAT_1016a0e4);
    }
  }
  return;
}

