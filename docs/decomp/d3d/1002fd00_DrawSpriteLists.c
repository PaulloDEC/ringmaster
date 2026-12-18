// DrawSpriteLists @ 1002fd00
// callees: VisList_ForEach@10035980 FUN_1002fed0@1002fed0 FUN_100374b0@100374b0

void DrawSpriteLists(void)

{
  bool bVar1;
  undefined *puVar2;
  int *this;
  int *this_00;
  int unaff_ESI;
  int *this_01;
  int *this_02;
  
  this = (int *)0x0;
  puVar2 = FUN_100374b0();
  bVar1 = false;
  if (g_ReallyCloseActive == 1) {
    this_01 = (int *)(puVar2 + 0x218);
    this_02 = (int *)(puVar2 + 0x238);
    this_00 = (int *)(puVar2 + 600);
    DAT_101665ec = DAT_101665ec | 1;
    DAT_10166190 = 0x3c23d70a;
  }
  else {
    this = (int *)(puVar2 + 0x278);
    this_01 = (int *)(puVar2 + 0x1b8);
    this_02 = (int *)(puVar2 + 0x1f8);
    this_00 = (int *)(puVar2 + 0x1d8);
    if (*(int *)(puVar2 + 0x27c) != 0) {
      bVar1 = true;
    }
  }
  if (this_01[1] != 0) {
    FUN_1002fed0(this_01);
    VisList_ForEach(this_01,0x10166108,DrawSprite);
  }
  if ((this_02[1] != 0) || (bVar1)) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
    if (DAT_1016709c == 1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,2);
    }
    if (this_02[1] != 0) {
      FUN_1002fed0(this_02);
      VisList_ForEach(this_02,0x10166108,DrawSprite);
    }
    if (unaff_ESI == 1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,0);
      FUN_1002fed0(this);
      VisList_ForEach(this,0x10166108,DrawSprite);
    }
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
    if (DAT_1016709c == 1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
    }
  }
  if (this_00[1] != 0) {
    if (!bVar1) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,0);
    }
    FUN_1002fed0(this_00);
    VisList_ForEach(this_00,0x10166108,DrawSprite);
  }
  if ((bVar1) || (this_00[1] != 0)) {
    (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,DAT_1016721c);
  }
  return;
}

