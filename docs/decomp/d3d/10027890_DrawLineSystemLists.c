// DrawLineSystemLists @ 10027890
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980

void __cdecl DrawLineSystemLists(char param_1)

{
  undefined *puVar1;
  undefined *this;
  
  if (cv_DrawLineSystems != 0) {
    puVar1 = FUN_100374b0();
    if (param_1 == '\x01') {
      if (g_ReallyCloseActive == 1) {
        this = puVar1 + 0x398;
      }
      else {
        this = puVar1 + 0x378;
      }
    }
    else {
      this = puVar1 + 0x358;
      if (g_ReallyCloseActive != 1) {
        this = puVar1 + 0x338;
      }
    }
    if (*(int *)(this + 4) != 0) {
      if ((&DAT_10167394)[DAT_10167228] != 0) {
        (*g_D3DDevice->lpVtbl->SetTexture)(g_D3DDevice,0,(void *)0x0);
        (&DAT_10167394)[DAT_10167228] = 0;
      }
      if ((param_1 == '\x01') && (DAT_1016709c == 1)) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,2);
      }
      else {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
      }
      if (cv_FogEnable != 0) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,0);
      }
      VisList_ForEach(this,0x10166108,DrawLineSystemObject);
      if (cv_FogEnable != 0) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,1);
      }
      if ((param_1 == '\x01') && (DAT_1016709c == 1)) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
      }
    }
  }
  return;
}

