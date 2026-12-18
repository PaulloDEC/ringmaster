// DrawSky @ 1001eed0
// callees: DrawSprite@1002dfd0 FUN_1001ee00@1001ee00 State_EndTranslucent@1001ae20 State_BeginTranslucent@1001ade0 FUN_1002c1f0@1002c1f0

void DrawSky(void)

{
  char cVar1;
  void *pvVar2;
  bool bVar3;
  int iVar4;
  ulong uStack_4;
  
  bVar3 = false;
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,0);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGTABLESTART,cv_SkyFogNearZ);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGTABLEEND,cv_SkyFogFarZ);
  (*g_D3DDevice->lpVtbl->GetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,&uStack_4);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,1);
  iVar4 = 0;
  if (0 < *(int *)(g_SceneDesc + 0xa4)) {
    do {
      pvVar2 = *(void **)(*(int *)(g_SceneDesc + 0xa0) + iVar4 * 4);
      if ((*(byte *)((int)pvVar2 + 0x28) & 1) != 0) {
        cVar1 = *(char *)((int)pvVar2 + 0x76);
        if (cVar1 == '\x02') {
          if ((*(int *)(**(int **)((int)pvVar2 + 0x140) + 0x50) == 0) ||
             ((*(uint *)(*(int *)(**(int **)(**(int **)((int)pvVar2 + 0x140) + 0x4c) + 0x14) + 0x4c)
               >> 3 & 1) == 0)) {
            if (bVar3) {
              (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
              (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,2);
              State_EndTranslucent();
              bVar3 = false;
            }
          }
          else if (!bVar3) {
            State_BeginTranslucent();
            bVar3 = true;
            FUN_1001ee00((int)pvVar2);
            goto LAB_1001f04f;
          }
          FUN_1001ee00((int)pvVar2);
        }
        else if (cVar1 == '\a') {
          if (*(char *)((int)pvVar2 + 0x3b) == -1) {
            if (bVar3) {
              State_EndTranslucent();
              bVar3 = false;
            }
          }
          else if (!bVar3) {
            State_BeginTranslucent();
            bVar3 = true;
            FUN_1002c1f0(0x1016a208,(int)pvVar2);
            goto LAB_1001f04f;
          }
          FUN_1002c1f0(0x1016a208,(int)pvVar2);
        }
        else if (cVar1 == '\x03') {
          if (!bVar3) {
            State_BeginTranslucent();
            bVar3 = true;
          }
          DrawSprite(2.9707108e-29,pvVar2);
        }
      }
LAB_1001f04f:
      iVar4 = iVar4 + 1;
    } while (iVar4 < *(int *)(g_SceneDesc + 0xa4));
    if (bVar3) {
      State_EndTranslucent();
    }
  }
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,DAT_1016721c);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGTABLESTART,cv_FogNearZ);
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGTABLEEND,cv_FogFarZ);
  (*g_D3DDevice->lpVtbl->SetTextureStageState)(g_D3DDevice,1,D3DTSS_COLOROP,uStack_4);
  return;
}

