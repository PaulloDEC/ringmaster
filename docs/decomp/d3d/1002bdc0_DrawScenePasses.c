// DrawScenePasses @ 1002bdc0
// callees: DrawSpriteLists@1002fd00 DrawClosePass@1002b9a0 Pass_WorldModels@10030aa0 Pass_TranslucentModels@1002b840 Pass_Particles@1002c150 DrawLineSystemLists@10027890 Pass_CanvasesBlended@10026980 Pass_PolyGrids_a@1002d8e0 Pass_PolyGrids_b@1002d990 Pass_CanvasesSolid@100268d0 State_BeginTranslucent@1001ade0 DrawTranslucentWorldModels@10030ce0 State_EndTranslucent@1001ae20 Pass_PolygonDecals@1002ba70 SurfSprites_CheckReset@100161c0 Pass_SolidModels@1002b7d0

void DrawScenePasses(void)

{
  SurfSprites_CheckReset();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_SolidModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_WorldModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_PolyGrids_a();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_CanvasesSolid();
  (**(code **)(g_RenderStruct + 0x30))();
  State_BeginTranslucent();
  Pass_PolygonDecals();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_TranslucentModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_Particles();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_PolyGrids_b();
  (**(code **)(g_RenderStruct + 0x30))();
  DrawLineSystemLists('\0');
  (**(code **)(g_RenderStruct + 0x30))();
  DrawLineSystemLists('\x01');
  (**(code **)(g_RenderStruct + 0x30))();
  DrawTranslucentWorldModels();
  (**(code **)(g_RenderStruct + 0x30))();
  Pass_CanvasesBlended();
  (**(code **)(g_RenderStruct + 0x30))();
  DrawSpriteLists();
  (**(code **)(g_RenderStruct + 0x30))();
  State_EndTranslucent();
  if ((cv_ReallyClose == 0) || (DAT_1016655c != 0)) {
    return;
  }
  DrawClosePass();
  return;
}

