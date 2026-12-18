// SetStage0Modulate @ 1001acd0
// callees:

void SetStage0Modulate(void)

{
  if (cv_UseDX6Commands == 0) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_TEXTUREMAPBLEND,4);
    return;
  }
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_COLOROP,4);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_COLORARG1,2);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_COLORARG2,0);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_ALPHAOP,4);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_ALPHAARG1,2);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,0,D3DTSS_ALPHAARG2,0);
  return;
}

