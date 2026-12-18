// CanvasDefaults_Blend @ 10025b50
// callees:

void __fastcall CanvasDefaults_Blend(int param_1)

{
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,(ulong *)(param_1 + 4));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
  *(undefined4 *)(param_1 + 0x1c) = 1;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ZENABLE,(ulong *)(param_1 + 8));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,1);
  *(undefined4 *)(param_1 + 0x20) = 1;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,(ulong *)(param_1 + 0xc));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,0);
  *(undefined4 *)(param_1 + 0x24) = 0;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,(ulong *)(param_1 + 0x10));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
  *(undefined4 *)(param_1 + 0x28) = 5;
  (*g_D3DDevice->lpVtbl->GetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,(ulong *)(param_1 + 0x14));
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
  *(undefined4 *)(param_1 + 0x2c) = 6;
  return;
}

