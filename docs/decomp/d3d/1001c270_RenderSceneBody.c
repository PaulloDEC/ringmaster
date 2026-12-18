// RenderSceneBody @ 1001c270
// callees: FUN_10033a00@10033a00 FUN_10027380@10027380 FUN_1001ac80@1001ac80 FUN_1001c7c0@1001c7c0 FUN_100267e0@100267e0 DrawLightmap1Pass@100325d0 FUN_10019e80@10019e80 FUN_10019e90@10019e90 DrawLightmapPass2@1000c6f0 FUN_10027330@10027330 FUN_1001c800@1001c800 FUN_1001ac90@1001ac90 FUN_1002b980@1002b980 FUN_10027790@10027790 r_SetSoftSky@100305d0 FUN_10011b10@10011b10 FUN_100273a0@100273a0 FUN_1000a3e0@1000a3e0 FUN_1001c8e0@1001c8e0 FUN_1001ac60@1001ac60 FUN_1001dc90@1001dc90 FUN_10033950@10033950 __ftol@10037fcc FUN_100362c0@100362c0 FUN_1001c840@1001c840 FUN_100374b0@100374b0 FUN_10013be0@10013be0 DrawScenePasses@1002bdc0 FUN_10036db0@10036db0 FUN_1001c0c0@1001c0c0 FUN_1001c180@1001c180 QueuePolygonDecals@1000d460 DrawWorld_Prepass_1001e2d0@1001e2d0

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void RenderSceneBody(void)

{
  char cVar1;
  int iVar2;
  undefined4 uVar3;
  undefined *puVar4;
  int *piVar5;
  int iVar6;
  longlong lVar7;
  longlong lVar8;
  longlong lVar9;
  int in_stack_00000004;
  LARGE_INTEGER local_48;
  undefined4 local_40 [16];
  
  FUN_1001ac60(&local_48,0);
  FUN_1001c180(local_40,0,0x3f800000,0,0,0,0,0x3f800000,0,0,0,0,0x3f800000,0,0,0,0,0x3f800000);
  (*g_D3DDevice->lpVtbl->SetTransform)(g_D3DDevice,1,local_40);
  FUN_1001c0c0(&DAT_10166264,local_40);
  (*g_D3DDevice->lpVtbl->SetTransform)(g_D3DDevice,2,local_40);
  FUN_1001c0c0((undefined4 *)&DAT_10166224,local_40);
  (*g_D3DDevice->lpVtbl->SetTransform)(g_D3DDevice,3,local_40);
  FUN_1002b980();
  FUN_10019e80();
  FUN_100267e0();
  DAT_101218b8 = 0;
  if (cv_DrawEnable != 0) {
    if (*g_SceneDesc == 2) {
      if (DAT_10166fac == '\x01') {
        FUN_1001dc90();
        DrawWorld_Prepass_1001e2d0();
      }
      _DAT_1011fb7c = 1;
      puVar4 = FUN_100374b0();
      FUN_100362c0((int)puVar4);
      iVar6 = g_SceneDesc[0x39];
      piVar5 = (int *)g_SceneDesc[0x38];
      if (0 < iVar6) {
        do {
          iVar2 = *piVar5;
          if ((((iVar2 != 0) && (cVar1 = *(char *)(iVar2 + 0x76), -1 < cVar1)) && (cVar1 < '\v')) &&
             (*(code **)(&ObjTypeTable + cVar1 * 0x14) != (code *)0x0)) {
            (**(code **)(&ObjTypeTable + cVar1 * 0x14))(iVar2);
          }
          piVar5 = piVar5 + 1;
          iVar6 = iVar6 + -1;
        } while (iVar6 != 0);
      }
      FUN_10027790();
    }
    else {
      FUN_1001c8e0(0);
      DAT_10166ca8 = (uint)(DAT_10167214 != 0);
      _DAT_10166ca0 = 0;
      _DAT_10166ca4 = 1;
      if (DAT_10167210 == 0) {
        r_SetSoftSky();
      }
      else {
        FUN_10033950();
      }
      _DAT_1011fb7c = 1;
      FUN_10036db0((uint)(DAT_1016655c != 0));
      _DAT_1011fb7c = 1;
      if (((DAT_1016655c == 0) && (FUN_10011b10(&DAT_1011faf8,in_stack_00000004), DAT_1016655c == 0)
          ) && (FUN_10013be0(0x1011faf8), DAT_1016655c == 0)) {
        FUN_100267e0();
        puVar4 = FUN_100374b0();
        uVar3 = *(undefined4 *)(puVar4 + 0xc);
        puVar4 = FUN_100374b0();
        *(uint *)(puVar4 + 0xc) = *(uint *)(puVar4 + 0xc) & 0xfffffffe;
        FUN_10019e80();
        FUN_10036db0(1);
        puVar4 = FUN_100374b0();
        *(undefined4 *)(puVar4 + 0xc) = uVar3;
        if (DAT_10167210 == 0) {
          r_SetSoftSky();
        }
        else {
          FUN_10033950();
        }
      }
      if (DAT_10166fac == '\x01') {
        FUN_1001dc90();
        DrawWorld_Prepass_1001e2d0();
      }
      FUN_1001c800(DAT_10166fb0);
      DAT_10166fb0 = (int *)0x0;
      QueuePolygonDecals();
      FUN_1000a3e0();
      if (DAT_10167210 == 0) {
        DrawLightmapPass2();
      }
      else {
        DrawLightmap1Pass();
      }
      if (DAT_10167210 == 0) {
        r_SetSoftSky();
      }
      else {
        FUN_10033a00();
      }
      if (DAT_10166fb8 != 0) {
        FUN_10027330(0);
        FUN_100273a0();
        FUN_10027380();
      }
      if (DAT_10166fb4 != (undefined4 *)0x0) {
        if ((&DAT_10167394)[DAT_10167228] != 0) {
          (*g_D3DDevice->lpVtbl->SetTexture)(g_D3DDevice,0,(void *)0x0);
          (&DAT_10167394)[DAT_10167228] = 0;
        }
        FUN_1001c840(DAT_10166fb4);
        DAT_10166fb4 = (undefined4 *)0x0;
      }
    }
    FUN_10019e90();
    iVar6 = cv_FogEnable;
    if (*g_SceneDesc == 2) {
      cv_FogEnable = 0;
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,0);
    }
    else {
      iVar6 = in_stack_00000004;
    }
    FUN_1001ac80(&local_48);
    DrawScenePasses();
    if (*g_SceneDesc == 2) {
      cv_FogEnable = iVar6;
    }
    if (cv_FogEnable != 0) {
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,1);
    }
    piVar5 = (int *)g_SceneDesc[1];
    iVar6 = FUN_1001ac90((int *)&local_48);
    *piVar5 = *piVar5 + iVar6;
    if (((cv_LightAddPoly != 0) && (DAT_1016720c != 0)) &&
       ((0.001 <= *(float *)(in_stack_00000004 + 0x5c) ||
        ((0.001 <= *(float *)(in_stack_00000004 + 0x60) ||
         (0.001 <= *(float *)(in_stack_00000004 + 100))))))) {
      lVar7 = __ftol();
      lVar8 = __ftol();
      lVar9 = __ftol();
      _DAT_10166c18 = (float)DAT_10166124;
      in_stack_00000004 = CONCAT13(0xbf,CONCAT21(CONCAT11((char)lVar7,(char)lVar8),(char)lVar9));
      _DAT_10166c1c = (float)DAT_10166128;
      _DAT_10166c28 = in_stack_00000004;
      _DAT_10166c48 = in_stack_00000004;
      _DAT_10166c68 = in_stack_00000004;
      _DAT_10166c88 = in_stack_00000004;
      _DAT_10166c38 = (float)DAT_1016612c;
      _DAT_10166c5c = (float)DAT_10166130;
      _DAT_10166c3c = _DAT_10166c1c;
      _DAT_10166c58 = _DAT_10166c38;
      _DAT_10166c78 = _DAT_10166c18;
      _DAT_10166c7c = _DAT_10166c5c;
      FUN_1001c7c0();
      if (cv_FogEnable != 0) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,0);
      }
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,0);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,0);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,1);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,2);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,2);
      (*g_D3DDevice->lpVtbl->DrawPrimitive)(g_D3DDevice,D3DPT_TRIANGLEFAN,0x1c4,&DAT_10166c18,4,4);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ALPHABLENDENABLE,0);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZENABLE,DAT_1016721c);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
      (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
      if (cv_FogEnable != 0) {
        (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,1);
      }
    }
  }
  return;
}

