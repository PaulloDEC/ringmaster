// DrawClosePass @ 1002b9a0
// callees: State_BeginTranslucent@1001ade0 DrawSpriteLists@1002fd00 State_EndTranslucent@1001ae20 DrawLineSystemLists@10027890 Pass_TranslucentModels@1002b840 Pass_SolidModels@1002b7d0 Pass_CanvasesBlended@10026980 Pass_CanvasesSolid@100268d0

void DrawClosePass(void)

{
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  undefined4 local_4;
  
  local_10 = *(undefined4 *)(g_SceneDesc + 0xa8);
  local_c = *(undefined4 *)(g_SceneDesc + 0xac);
  local_8 = *(undefined4 *)(g_SceneDesc + 0xb0);
  local_4 = *(undefined4 *)(g_SceneDesc + 0xb4);
  (**(code **)(*DAT_1016723c + 0x30))(DAT_1016723c,1,&local_10,2);
  g_ReallyCloseActive = 1;
  Pass_SolidModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_CanvasesSolid();
  (**(code **)(g_RenderStruct + 0x30))();
  State_BeginTranslucent();
  DrawLineSystemLists('\0');
  (**(code **)(g_RenderStruct + 0x30))();
  DrawLineSystemLists('\x01');
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_TranslucentModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_CanvasesBlended();
  (**(code **)(g_RenderStruct + 0x30))();
  DrawSpriteLists();
  State_EndTranslucent();
  g_ReallyCloseActive = 0;
  return;
}

