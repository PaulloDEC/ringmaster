// State_AdditiveProbeEnd @ 1001ada0
// callees:

void State_AdditiveProbeEnd(void)

{
  int iVar1;
  
  iVar1 = 0x1b;
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,0);
  if (iVar1 != 0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
  }
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
  return;
}

