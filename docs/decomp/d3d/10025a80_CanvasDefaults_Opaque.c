// CanvasDefaults_Opaque @ 10025a80
// callees:

void __fastcall CanvasDefaults_Opaque(int param_1)

{
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,(ulong *)(param_1 + 4));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,0);
  *(undefined4 *)(param_1 + 0x1c) = 0;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ZENABLE,(ulong *)(param_1 + 8));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,1);
  *(undefined4 *)(param_1 + 0x20) = 1;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,(ulong *)(param_1 + 0xc));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
  *(undefined4 *)(param_1 + 0x24) = 1;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,(ulong *)(param_1 + 0x10));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
  *(undefined4 *)(param_1 + 0x28) = 5;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,(ulong *)(param_1 + 0x14));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
  *(undefined4 *)(param_1 + 0x2c) = 6;
  return;
}

