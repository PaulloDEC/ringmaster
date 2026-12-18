// r_RenderScene @ 1001d420
// callees: FUN_10038050@10038050 BuildWarbleTable@100114a0 RenderSceneBody@1001c270 FUN_1001ac60@1001ac60 DebugPrint@1001aab0 FUN_1001aa60@1001aa60 __ftol@10037fcc FUN_100315d0@100315d0 FUN_1001a9e0@1001a9e0 FUN_10023a80@10023a80 FUN_1001f590@1001f590 WorldWarble_Update@10016360 FUN_1003813e@1003813e SetupSceneView@100198c0

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4
r_RenderScene(undefined4 param_1,undefined1 param_2,undefined4 param_3,undefined1 param_4,
             undefined1 param_5)

{
  int iVar1;
  float fVar2;
  int iVar3;
  void *pvVar4;
  int iVar5;
  int iVar6;
  undefined4 unaff_EBP;
  undefined4 unaff_ESI;
  byte *pbVar7;
  undefined1 *puVar8;
  undefined4 unaff_EDI;
  float10 fVar9;
  longlong lVar10;
  undefined1 unaff_retaddr;
  int *in_stack_00002efc;
  undefined8 uVar11;
  int *piVar12;
  
  FUN_10038050(unaff_retaddr);
  FUN_1001ac60(&param_4,0);
  if (in_stack_00002efc == (int *)0x0) {
    return 0;
  }
  if (DAT_10166740 == (int *)0x0) {
    return 0;
  }
  if (g_D3DDevice == (IDirect3DDevice3 *)0x0) {
    return 0;
  }
  if (DAT_10166738 == 0) {
    return 0;
  }
  if (_g_In3D == 0) {
    return 0;
  }
  DAT_101667c0 = cv_Saturate;
  if (((DAT_10167210 == 0) && (cv_FogEnable != 0)) || (DAT_10167090 == 0)) {
    DAT_101667c0 = 0;
  }
  if (_g_InOptimized2D != 0) {
    DebugPrint(0,(byte *)s_Error__tried_to_render_3D_while_i_10045410,unaff_EBP);
    return 0;
  }
  if (cv_DrawPortals == 0) {
LAB_1001d4dc:
    DAT_10167220 = 0;
  }
  else {
    iVar3 = FUN_1001f590();
    DAT_10167220 = 1;
    if (iVar3 == 0) goto LAB_1001d4dc;
  }
  WorldWarble_Update(&DAT_101658d0,(int)in_stack_00002efc);
  fVar2 = (float)in_stack_00002efc[0x1a];
  if (0.0 <= fVar2) {
    if (0.5 < fVar2) {
      fVar2 = 0.5;
    }
  }
  else {
    fVar2 = 0.001;
  }
  _DAT_10167048 = _DAT_10167048 + fVar2;
  _DAT_1016704c = _DAT_1016704c + fVar2;
  piVar12 = DAT_10166740;
  iVar3 = (**(code **)(*DAT_10166740 + 0x60))();
  if ((iVar3 == -0x7789fe3e) && (iVar3 = (**(code **)(*DAT_10166740 + 0x6c))(), iVar3 == 0)) {
    (**(code **)(*DAT_10166744 + 0x6c))();
    (**(code **)(*DAT_10166748 + 0x6c))(DAT_10166748);
    FUN_10023a80();
  }
  if ((DAT_101668a0 == 0) || (cv_LightSaturate != _DAT_101667ec)) {
    FUN_100315d0();
    _DAT_101667ec = cv_LightSaturate;
    DAT_101668a0 = 1;
  }
  uVar11 = CONCAT44(unaff_ESI,unaff_EDI);
  _DAT_1011f87c = _cv_EnvPanSpeed * (float)in_stack_00002efc[0x31] + 0.5;
  _DAT_1011f88c = _cv_EnvPanSpeed * (float)in_stack_00002efc[0x33] + 0.5;
  _DAT_1011f95c = (1.0 / _cv_EnvScale) * 0.003937008;
  _DAT_1011f98c = _DAT_1011f95c;
  iVar3 = SetupSceneView(in_stack_00002efc,(uint)&param_5);
  if (iVar3 == 0) goto LAB_1001db15;
  if (DAT_1016689c != *DAT_101660fc) {
    DAT_1016689c = 0;
    if (DAT_10166898 != (LPVOID)0x0) {
      FUN_1001aa60(DAT_10166898);
      DAT_10166898 = (LPVOID)0x0;
    }
    if ((*DAT_101660fc != 0) &&
       (iVar3 = (**(code **)(g_RenderStruct + 4))(*DAT_101660fc,&param_2,uVar11), iVar3 != 0)) {
      DAT_10166898 = FUN_1001a9e0(*(int *)(iVar3 + 0xcc) * *(int *)(iVar3 + 200));
      if (DAT_10166898 != (void *)0x0) {
        iVar5 = *(int *)(iVar3 + 0xcc);
        param_1 = *(byte **)(iVar3 + 0xd4);
        if (iVar5 != 0) {
          pvVar4 = DAT_10166898;
          do {
            iVar6 = *(int *)(iVar3 + 200);
            if (iVar6 != 0) {
              pbVar7 = param_1;
              do {
                iVar1 = *(int *)(iVar3 + 0xb8) + 0x18 + (uint)*pbVar7 * 4;
                pbVar7[(int)pvVar4 - (int)param_1] =
                     (byte)(((uint)*(byte *)(*(int *)(iVar3 + 0xb8) + 0x1b + (uint)*pbVar7 * 4) +
                             (uint)*(byte *)(iVar1 + 2) + (uint)*(byte *)(iVar1 + 1)) / 3);
                pbVar7 = pbVar7 + 1;
                iVar6 = iVar6 + -1;
              } while (iVar6 != 0);
            }
            param_1 = param_1 + *(int *)(iVar3 + 0xd0);
            pvVar4 = (void *)((int)pvVar4 + *(int *)(iVar3 + 200));
            iVar5 = iVar5 + -1;
          } while (iVar5 != 0);
        }
      }
      DAT_101667b8 = *(undefined4 *)(iVar3 + 200);
      _DAT_101667bc = *(undefined4 *)(iVar3 + 0xcc);
      DAT_1016685c = *(int *)(iVar3 + 200) + -1;
      DAT_10166860 = *(int *)(iVar3 + 0xcc) + -1;
      DAT_1016689c = *DAT_101660fc;
      (**(code **)(g_RenderStruct + 8))();
    }
  }
  if (_DAT_10166fe8 <= g_LightScale) {
    fVar2 = g_LightScale - _DAT_10166fe8;
  }
  else {
    fVar2 = _DAT_10166fe8 - g_LightScale;
  }
  if (0.001 < fVar2) {
LAB_1001d83b:
    puVar8 = &LightScaleTabR;
    lVar10 = __ftol();
    iVar5 = 0x100;
    iVar3 = 0;
    do {
      *puVar8 = (char)((uint)iVar3 >> 0x10);
      puVar8 = puVar8 + 1;
      iVar5 = iVar5 + -1;
      iVar3 = iVar3 + (int)lVar10;
    } while (iVar5 != 0);
    puVar8 = &LightScaleTabG;
    lVar10 = __ftol();
    iVar5 = 0x100;
    iVar3 = 0;
    do {
      *puVar8 = (char)((uint)iVar3 >> 0x10);
      puVar8 = puVar8 + 1;
      iVar5 = iVar5 + -1;
      iVar3 = iVar3 + (int)lVar10;
    } while (iVar5 != 0);
    puVar8 = &LightScaleTabB;
    lVar10 = __ftol();
    iVar5 = 0x100;
    iVar3 = 0;
    do {
      *puVar8 = (char)((uint)iVar3 >> 0x10);
      puVar8 = puVar8 + 1;
      iVar5 = iVar5 + -1;
      iVar3 = iVar3 + (int)lVar10;
    } while (iVar5 != 0);
    _DAT_10166fe8 = g_LightScale;
    _DAT_10166fec = DAT_10166584;
    _DAT_10166ff0 = DAT_10166588;
  }
  else {
    if (_DAT_10166fec <= DAT_10166584) {
      fVar2 = DAT_10166584 - _DAT_10166fec;
    }
    else {
      fVar2 = _DAT_10166fec - DAT_10166584;
    }
    if (0.001 < fVar2) goto LAB_1001d83b;
    if (_DAT_10166ff0 <= DAT_10166588) {
      fVar2 = DAT_10166588 - _DAT_10166ff0;
    }
    else {
      fVar2 = _DAT_10166ff0 - DAT_10166588;
    }
    if (0.001 < fVar2) goto LAB_1001d83b;
  }
  DAT_10166fbc = 0;
  DAT_10166fb8 = 0;
  DAT_10166fb4 = 0;
  DAT_10166fb0 = 0;
  DAT_10166fdc = 0;
  *(undefined4 *)(g_RenderStruct + 0x50) = 0;
  *(undefined4 *)(g_RenderStruct + 0x4c) = 0;
  _DAT_1011fb78 = 0;
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FILLMODE,3 - (cv_Wireframe != 0));
  if (cv_ShowPortalBounds == 0) {
    _DAT_1016a188 = &LAB_1001d400;
    RenderSceneBody();
    _DAT_1016a188 = (undefined1 *)0x0;
  }
  (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FILLMODE,3);
  if (cv_ShowTextureCounts != 0) {
    DebugPrint(0,(byte *)s_Texture_changes___d_100453fc,DAT_10166714);
    DebugPrint(0,(byte *)s_Texture_uploads___d_100453e8,DAT_101665f8);
  }
  if (cv_ShowPolyCounts != 0) {
    (**(code **)(g_RenderStruct + 0x20))(s_World_Polies_Processed___d_100453cc,DAT_10166604);
    (**(code **)(g_RenderStruct + 0x20))(s_World_Polies_Drawn___d_100453b4,DAT_10166624);
    (**(code **)(g_RenderStruct + 0x20))(s_Num_Light_Tests___d_100453a0,DAT_10166648);
    (**(code **)(g_RenderStruct + 0x20))
              (s_Num_Lit_Polies___d__textured_and_10045370,DAT_1016659c,DAT_101665f0);
    (**(code **)(g_RenderStruct + 0x20))(s_Model_triangles_drawn___d_10045354,DAT_101665e4);
    (**(code **)(g_RenderStruct + 0x20))(s_Particles_drawn___d_10045340,DAT_101660f4);
    (**(code **)(g_RenderStruct + 0x20))(s_Num_Clip_Tests___d_1004532c,DAT_10166608);
    (**(code **)(g_RenderStruct + 0x20))(s_Visible_Leaves___d_10045318,DAT_10166100);
    (**(code **)(g_RenderStruct + 0x20))(s_Sky_Portals___d_10045308,DAT_10166630);
    (**(code **)(g_RenderStruct + 0x20))(s_Sky_Polies__fragments____d_100452ec,DAT_101665e8);
    (**(code **)(g_RenderStruct + 0x20))
              (s_Visible_lights___d__rejected___d_100452c8,g_DynLightCount,DAT_1016660c);
    (**(code **)(g_RenderStruct + 0x20))(s_Texture_upload_saves___d_100452ac,DAT_101660f8);
    (**(code **)(g_RenderStruct + 0x20))(s_Triangles___d_1004529c,DAT_10166628);
  }
  if (cv_ShowFillInfo != 0) {
    (**(code **)(g_RenderStruct + 0x20))(s_Tri_area_drawn____3f_10045284,(double)_DAT_10166610);
    (**(code **)(g_RenderStruct + 0x20))
              (s_Overdraw____3f_10045274,
               (double)(_DAT_10166610 /
                       (float)((DAT_10166130 - DAT_10166128) * (DAT_1016612c - DAT_10166124))));
  }
LAB_1001db15:
  if ((DAT_1016692c == 0) || (cv_WarbleScale != _DAT_101667b0)) {
    DebugPrint(9,(byte *)s_Rebuilding_warble_table_1004525c,piVar12);
    BuildWarbleTable();
    DAT_1016692c = 1;
    _DAT_101667b0 = cv_WarbleScale;
  }
  _DAT_1011f944 = _cv_WarbleSpeed * *(float *)(g_SceneDesc + 0x68) + _DAT_1011f944;
  fVar9 = FUN_1003813e((double)_DAT_1011f944);
  _DAT_1011fad0 = (float)((float10)_DAT_1011f944 - fVar9);
  DAT_10166c98 = DAT_10166c98 + 1;
  return 0;
}

