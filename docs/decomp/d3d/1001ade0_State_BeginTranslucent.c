// State_BeginTranslucent @ 1001ade0
// callees:

void State_BeginTranslucent(void)

{
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
  return;
}

