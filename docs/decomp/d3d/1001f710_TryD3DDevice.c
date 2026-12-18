// TryD3DDevice @ 1001f710
// callees: FUN_1000c6b0@1000c6b0 SetStage0Modulate@1001acd0 FUN_10033a00@10033a00 DebugPrint@1001aab0 State_AdditiveProbeBegin@1001ad60 FUN_10033950@10033950 FUN_1000c6d0@1000c6d0 DirectDrawCreate@10037f70 ShowCursor@EXTERNAL:00000044 FUN_1001a0a0@1001a0a0 FUN_1001f5e0@1001f5e0 State_AdditiveProbeEnd@1001ada0 ChooseTextureFormats@10022d50

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */
/* WARNING: Exceeded maximum restarts with more pending */

undefined4 __cdecl TryD3DDevice(int param_1)

{
  uint uVar1;
  IDirect3DDevice3 *pIVar2;
  int iVar3;
  long lVar4;
  int iVar5;
  undefined4 *puVar6;
  ulong *puVar7;
  void **ppvVar8;
  undefined4 *puVar9;
  int in_stack_0000001c;
  undefined1 auStackY_6fc [128];
  undefined4 uVar10;
  ulong fvf;
  undefined4 uVar11;
  int *verts;
  undefined4 uVar12;
  ulong n;
  undefined4 uVar13;
  ulong flags;
  undefined4 *puVar14;
  char *pcVar15;
  IDirect3DDevice3 **ppIVar16;
  undefined1 *puVar17;
  IDirect3DDevice3 **ppIVar18;
  undefined1 auStack_632 [2];
  IDirect3DDevice3 *local_630;
  IDirect3DDevice3 *local_62c;
  IDirect3DDevice3 *local_628;
  ulong auStack_624 [4];
  undefined4 uStack_614;
  undefined4 uStack_610;
  undefined4 uStack_60c;
  undefined4 uStack_608;
  undefined4 uStack_604;
  undefined4 uStack_600;
  undefined4 uStack_5fc;
  undefined4 uStack_5f4;
  undefined4 auStack_5f0 [3];
  undefined1 auStack_5e4 [4];
  ulong auStack_5e0 [10];
  int iStack_5b8;
  undefined4 auStack_594 [8];
  uint uStack_574;
  uint uStack_56c;
  undefined4 auStack_568 [29];
  undefined4 auStack_4f4 [63];
  undefined4 auStack_3f8 [64];
  void *pvStack_2f8;
  uint uStack_2f4;
  uint uStack_18c;
  undefined4 auStack_17c [95];
  
  ShowCursor(0);
  if (cv_RefRast == 0) {
    if (cv_RGBRast == 0) {
      if (cv_MMXRast == 0) {
        local_628 = (IDirect3DDevice3 *)0x6e1520c0;
        local_630 = (IDirect3DDevice3 *)0x11cf46aa;
        local_62c = (IDirect3DDevice3 *)0x6f81;
      }
      else {
        DAT_1016676c = 0x800;
        local_630 = (IDirect3DDevice3 *)0x11d0d6f3;
        local_62c = (IDirect3DDevice3 *)0xa000ab89;
        local_628 = (IDirect3DDevice3 *)0x294105c9;
      }
    }
    else {
      DAT_1016676c = 0x800;
      local_630 = (IDirect3DDevice3 *)0x11cf2673;
      local_62c = (IDirect3DDevice3 *)0xaa001aa3;
      local_628 = (IDirect3DDevice3 *)0x5633b900;
    }
  }
  else {
    (**(code **)(g_RenderStruct + 0x20))();
    local_628 = (IDirect3DDevice3 *)0x294105c9;
    DAT_1016676c = 0x800;
    local_630 = (IDirect3DDevice3 *)0x11d113e9;
    local_62c = (IDirect3DDevice3 *)0xa000aa89;
  }
  DAT_10166738 = (IDirect3DDevice3 *)0x0;
  ppIVar16 = *(IDirect3DDevice3 ***)(param_1 + 0x20);
  iVar3 = DirectDrawCreate();
  if (iVar3 == 0) {
    iVar3 = (*local_62c->lpVtbl->QueryInterface)();
    (*local_62c->lpVtbl->Release)(local_62c);
    if (iVar3 == 0) {
      iVar3 = (**(code **)(g_RenderStruct + 0x24))();
      if (iVar3 != 0) {
        (**(code **)(g_RenderStruct + 0x28))();
      }
      lVar4 = (*DAT_10166738->lpVtbl->End)(DAT_10166738,*(ulong *)(in_stack_0000001c + 0x1a4));
      if (lVar4 == 0) {
        if (DAT_101667c4 == 0) {
          ppIVar16 = (IDirect3DDevice3 **)0x1001f8fd;
          lVar4 = (*DAT_10166738->lpVtbl->GetRenderState)
                            (DAT_10166738,*(D3DRENDERSTATETYPE *)(in_stack_0000001c + 0x194),
                             *(ulong **)(in_stack_0000001c + 0x198));
          if (lVar4 != 0) {
            pcVar15 = s_SetDisplayMode_failed__1004571c;
            goto LAB_100202d3;
          }
        }
        ppIVar16 = (IDirect3DDevice3 **)0x1001f91f;
        lVar4 = (*DAT_10166738->lpVtbl->QueryInterface)(DAT_10166738,&DAT_10042398,&DAT_10167234);
        if (lVar4 == 0) {
          ppIVar16 = (IDirect3DDevice3 **)DAT_10166738;
          if ((DAT_101667c4 == 0) && (DAT_101667ac == 0)) {
            puVar7 = auStack_5e0 + 5;
            for (iVar3 = 0x1f; iVar3 != 0; iVar3 = iVar3 + -1) {
              *puVar7 = 0;
              puVar7 = puVar7 + 1;
            }
            iStack_5b8 = (cv_TripleBuffer != 0) + 1;
            auStack_5e0[5] = 0x7c;
            auStack_5e0[6] = 0x21;
            auStack_568[1] = 0x2218;
            ppIVar18 = &DAT_10166740;
            lVar4 = (*DAT_10166738->lpVtbl->DeleteViewport)(DAT_10166738,auStack_5e0 + 5);
            if (lVar4 != 0) {
              if (auStack_5e0[8] != 2) goto LAB_1001fa64;
              DebugPrint(0,(byte *)s_Unable_to_use_triple_buffering__100456bc,ppIVar18);
              auStack_5e0[8] = 1;
              ppIVar16 = &DAT_10166740;
              lVar4 = (*DAT_10166738->lpVtbl->DeleteViewport)(DAT_10166738,auStack_5e0 + 3);
              if (lVar4 != 0) {
                pcVar15 = s_Unable_to_create_a_primary_surfa_10045698;
                goto LAB_100202d3;
              }
            }
            DAT_10166744 = (IDirect3DDevice3 *)0x0;
            (*DAT_10166740->lpVtbl->BeginScene)(DAT_10166740);
            if (DAT_10166744 == (IDirect3DDevice3 *)0x0) {
              pcVar15 = s_Couldn_t_get_pointer_to_offscree_1004566c;
            }
            else {
LAB_1001fb24:
              lVar4 = (*DAT_10166740->lpVtbl->QueryInterface)
                                (DAT_10166740,&DAT_100423b8,(void **)&DAT_1016674c);
              if (lVar4 < 0) {
                DAT_1016674c = 0;
              }
              iVar5 = 4;
              puVar14 = auStack_568;
              for (iVar3 = 0x19; iVar3 != 0; iVar3 = iVar3 + -1) {
                *puVar14 = 0;
                puVar14 = puVar14 + 1;
              }
              auStack_568[0] = 100;
              do {
                uVar13 = 0x1000400;
                uVar12 = 0;
                uVar11 = 0;
                (*DAT_10166744->lpVtbl->AddViewport)(DAT_10166744,(void *)0x0);
                uVar10 = 1;
                (*DAT_10166740->lpVtbl->GetDirect3D)(DAT_10166740,(void **)0x0);
                iVar5 = iVar5 + -1;
              } while (iVar5 != 0);
              DAT_10167078 = 1;
              iVar3 = (**(code **)(*DAT_10167234 + 0x28))
                                (DAT_10167234,auStackY_6fc + 0xa0,&LAB_1001f5a0,0,uVar10,uVar11,
                                 uVar12,uVar13);
              if ((iVar3 == 0) && (DAT_10167078 == 0)) {
                puVar7 = auStack_5e0;
                uVar10 = *(undefined4 *)(in_stack_0000001c + 0x194);
                for (iVar3 = 0x1f; puVar7 = puVar7 + 1, iVar3 != 0; iVar3 = iVar3 + -1) {
                  *puVar7 = 0;
                }
                auStack_5e0[3] = *(undefined4 *)(in_stack_0000001c + 0x198);
                uStack_574 = DAT_1016676c | 0x20000;
                auStack_5e0[1] = 0x7c;
                auStack_5e0[2] = 0x1007;
                puVar14 = &DAT_10167058;
                puVar6 = auStack_594;
                for (iVar3 = 8; iVar3 != 0; iVar3 = iVar3 + -1) {
                  *puVar6 = *puVar14;
                  puVar14 = puVar14 + 1;
                  puVar6 = puVar6 + 1;
                }
                puVar14 = &DAT_10166748;
                auStack_5e0[4] = uVar10;
                lVar4 = (*DAT_10166738->lpVtbl->DeleteViewport)(DAT_10166738,auStack_5e0 + 1);
                if (lVar4 == 0) {
                  (*DAT_10166744->lpVtbl->GetCaps)(DAT_10166744,DAT_10166748,puVar14);
                  iVar3 = (**(code **)(*DAT_10167234 + 0x20))
                                    (DAT_10167234,auStack_632 + -0x12,DAT_10166744);
                  if (iVar3 == 0) {
                    iVar3 = (**(code **)(*DAT_10167234 + 0x18))();
                    if (iVar3 == 0) {
                      lVar4 = (*g_D3DDevice->lpVtbl->AddViewport)(g_D3DDevice,DAT_1016723c);
                      if (lVar4 == 0) {
                        puVar7 = auStack_624;
                        for (iVar3 = 0xb; iVar3 != 0; iVar3 = iVar3 + -1) {
                          *puVar7 = 0;
                          puVar7 = puVar7 + 1;
                        }
                        auStack_624[3] = *(undefined4 *)(in_stack_0000001c + 0x194);
                        uStack_614 = *(undefined4 *)(in_stack_0000001c + 0x198);
                        auStack_624[0] = 0x2c;
                        auStack_624[1] = 0;
                        auStack_624[2] = 0;
                        uStack_610 = 0xbf800000;
                        uStack_60c = 0x3f800000;
                        uStack_608 = 0x40000000;
                        uStack_604 = 0x40000000;
                        uStack_600 = 0;
                        uStack_5fc = 0x3f800000;
                        (**(code **)(*DAT_1016723c + 0x44))();
                        ppIVar16 = (IDirect3DDevice3 **)0x1001fd47;
                        lVar4 = (*g_D3DDevice->lpVtbl->SetCurrentViewport)(g_D3DDevice,DAT_1016723c)
                        ;
                        pIVar2 = g_D3DDevice;
                        if (lVar4 == 0) {
                          puVar14 = auStack_17c;
                          for (iVar3 = 0x5f; iVar3 != 0; iVar3 = iVar3 + -1) {
                            *puVar14 = 0;
                            puVar14 = puVar14 + 1;
                          }
                          ppvVar8 = &pvStack_2f8;
                          for (iVar3 = 0x5f; iVar3 != 0; iVar3 = iVar3 + -1) {
                            *ppvVar8 = (void *)0x0;
                            ppvVar8 = ppvVar8 + 1;
                          }
                          pvStack_2f8 = (void *)0x17c;
                          auStack_17c[0] = 0x17c;
                          (*DAT_10166738->lpVtbl->GetDirect3D)(DAT_10166738,&pvStack_2f8);
                          DAT_10167094 = uStack_2f4 >> 0x14 & 1;
                          DAT_10167098 = uStack_2f4 >> 0x11 & 1;
                          puVar14 = auStack_3f8;
                          for (iVar3 = 0x3f; iVar3 != 0; iVar3 = iVar3 + -1) {
                            *puVar14 = 0;
                            puVar14 = puVar14 + 1;
                          }
                          puVar14 = auStack_4f4;
                          for (iVar3 = 0x3f; iVar3 != 0; iVar3 = iVar3 + -1) {
                            *puVar14 = 0;
                            puVar14 = puVar14 + 1;
                          }
                          auStack_3f8[0] = 0xfc;
                          auStack_4f4[0] = 0xfc;
                          DAT_101670c4 = uStack_18c >> 0xc & 1;
                          (*pIVar2->lpVtbl->GetCaps)(pIVar2,auStack_3f8,auStack_4f4);
                          puVar14 = auStack_3f8;
                          if (((cv_RefRast != 0) || (cv_MMXRast != 0)) || (cv_RGBRast != 0)) {
                            puVar14 = auStack_4f4;
                          }
                          auStack_5f0[0] = 0x1000;
                          (*DAT_10166738->lpVtbl->GetLightState)
                                    (DAT_10166738,(ulong)auStack_5f0,auStack_624 + 1);
                          puVar17 = auStack_5e4;
                          uStack_5f4 = 0x4000;
                          (*DAT_10166738->lpVtbl->GetLightState)
                                    (DAT_10166738,(ulong)&uStack_5f4,(ulong *)&local_62c);
                          uVar1 = puVar14[3];
                          DAT_101670a4 = uVar1 >> 10 & 1;
                          DAT_101670b0 = uVar1 >> 0xc & 1;
                          iVar3 = puVar14[0x28];
                          DAT_101670a8 = uVar1 >> 9 & 1;
                          DAT_101670ac = uVar1 >> 8 & 1;
                          if (iVar3 == 0x800) {
                            DAT_101670b4 = 8;
                          }
                          else if (iVar3 == 0x400) {
                            DAT_101670b4 = 0x10;
                          }
                          else if (iVar3 == 0x200) {
                            DAT_101670b4 = 0x18;
                          }
                          else {
                            DAT_101670b4 = (-(uint)(iVar3 != 0x100) & 0xffffffdf) + 0x20;
                          }
                          iVar3 = puVar14[0x27];
                          if (iVar3 == 0x800) {
                            DAT_101670b8 = 8;
                          }
                          else if (iVar3 == 0x400) {
                            DAT_101670b8 = 0x10;
                          }
                          else if (iVar3 == 0x200) {
                            DAT_101670b8 = 0x18;
                          }
                          else {
                            DAT_101670b8 = (-(uint)(iVar3 != 0x100) & 0xffffffdf) + 0x20;
                          }
                          DAT_101670a0 = puVar14[0x1b] & 1;
                          DAT_10167084 = (uint)puVar14[0x1e] >> 4 & 1;
                          DAT_10167080 = (uint)puVar14[0x1d] >> 2 & 1;
                          DAT_1016708c = (uint)puVar14[0x23] >> 1 & 1;
                          DAT_1016721c = 1;
                          DAT_10167090 = (uint)puVar14[0x3d] >> 4 & 1;
                          DAT_10167088 = (uint)puVar14[0x23] >> 7 & 1;
                          DAT_101670c0 = local_630;
                          DAT_101670bc = local_628;
                          puVar6 = puVar14;
                          puVar9 = &DAT_101670c8;
                          for (iVar3 = 0x3f; pIVar2 = g_D3DDevice, iVar3 != 0; iVar3 = iVar3 + -1) {
                            *puVar9 = *puVar6;
                            puVar6 = puVar6 + 1;
                            puVar9 = puVar9 + 1;
                          }
                          puVar14 = puVar14 + 0x19;
                          puVar6 = &DAT_101671c4;
                          for (iVar3 = 0xe; iVar3 != 0; iVar3 = iVar3 + -1) {
                            *puVar6 = *puVar14;
                            puVar14 = puVar14 + 1;
                            puVar6 = puVar6 + 1;
                          }
                          (*pIVar2->lpVtbl->SetTextureStageState)(pIVar2,0,D3DTSS_TEXCOORDINDEX,0);
                          (*g_D3DDevice->lpVtbl->SetTextureStageState)
                                    (g_D3DDevice,1,D3DTSS_TEXCOORDINDEX,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGTABLEMODE,3);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FOGENABLE,0);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ANTIALIAS,0);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_CULLMODE,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_COLORKEYENABLE,0)
                          ;
                          (*g_D3DDevice->lpVtbl->SetRenderState)
                                    (g_D3DDevice,D3DRS_ZENABLE,DAT_1016721c);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZWRITEENABLE,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_ZFUNC,4);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SPECULARENABLE,0)
                          ;
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SUBPIXEL,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SHADEMODE,2);
                          (*g_D3DDevice->lpVtbl->SetRenderState)
                                    (g_D3DDevice,D3DRS_TEXTUREPERSPECTIVE,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DITHERENABLE,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)
                                    (g_D3DDevice,D3DRS_TEXTUREADDRESSU,1);
                          (*g_D3DDevice->lpVtbl->SetRenderState)
                                    (g_D3DDevice,D3DRS_TEXTUREADDRESSV,1);
                          SetStage0Modulate();
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_WRAPU,0);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_WRAPV,0);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_FILLMODE,3);
                          (*g_D3DDevice->lpVtbl->SetRenderState)
                                    (g_D3DDevice,D3DRS_MIPMAPLODBIAS,cv_MipmapBias);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_SRCBLEND,5);
                          (*g_D3DDevice->lpVtbl->SetRenderState)(g_D3DDevice,D3DRS_DESTBLEND,6);
                          FUN_1000c6b0();
                          lVar4 = (*g_D3DDevice->lpVtbl->ValidateDevice)
                                            (g_D3DDevice,(ulong *)&local_630);
                          DAT_10167054 = (uint)(lVar4 == 0);
                          FUN_1000c6d0();
                          State_AdditiveProbeBegin();
                          lVar4 = (*g_D3DDevice->lpVtbl->ValidateDevice)
                                            (g_D3DDevice,(ulong *)&local_630);
                          DAT_1016709c = (uint)(lVar4 == 0);
                          State_AdditiveProbeEnd();
                          DAT_10167208 = ~DAT_101671cc >> 0xf & 1;
                          if ((DAT_10167208 == 0) || (DAT_10167214 = 1, (DAT_101671d4 & 0x10) == 0))
                          {
                            DAT_10167214 = 0;
                          }
                          if (((DAT_101671d4 & 1) == 0) ||
                             (DAT_10167218 = 1, (DAT_101671d8 & 4) == 0)) {
                            DAT_10167218 = 0;
                          }
                          if (((DAT_101671d4 & 2) == 0) ||
                             (DAT_1016720c = 1, (DAT_101671d8 & 2) == 0)) {
                            DAT_1016720c = 0;
                          }
                          DAT_10167224 = 0;
                          DAT_10167228 = 0;
                          DAT_10167210 = cv_Force1Pass;
                          if (cv_Force1Pass == 0) {
                            pcVar15 = s_Using_2_pass_lightmapping__10045518;
LAB_100202a0:
                            DebugPrint(0,(byte *)pcVar15,puVar17);
                          }
                          else {
                            FUN_10033950();
                            lVar4 = (*g_D3DDevice->lpVtbl->ValidateDevice)(g_D3DDevice,auStack_5e0);
                            if ((lVar4 != 0) || (DAT_101671c2 < 2)) {
                              DAT_10167210 = 0;
                              pcVar15 = s_Force1Pass_doesn_t_work_on_this_c_10045534;
                              goto LAB_100202a0;
                            }
                            (*g_D3DDevice->lpVtbl->SetTextureStageState)
                                      (g_D3DDevice,1,D3DTSS_MINFILTER,2);
                            (*g_D3DDevice->lpVtbl->SetTextureStageState)
                                      (g_D3DDevice,1,D3DTSS_MAGFILTER,2);
                            (*g_D3DDevice->lpVtbl->SetTextureStageState)
                                      (g_D3DDevice,1,D3DTSS_MIPFILTER,2);
                            DAT_10167224 = 1;
                            DebugPrint(0,(byte *)s_Using_1_pass_lightmapping__10045578,puVar17);
                            FUN_10033a00();
                          }
                          FUN_1001f5e0();
                          iVar3 = ChooseTextureFormats();
                          if (iVar3 != 0) {
                            _DAT_10167050 = 0x3f000000;
                            return 1;
                          }
                          goto LAB_100202dd;
                        }
                        pcVar15 = s_IDirect3DDevice2__SetCurrentView_10045594;
                      }
                      else {
                        pcVar15 = s_IDirect3DDevice2__AddViewport_fa_100455c4;
                      }
                    }
                    else {
                      pcVar15 = s_Unable_to_create_Direct3D_viewpo_100455ec;
                    }
                  }
                  else {
                    pcVar15 = s_Failed_to_create_device__10045610;
                  }
                }
                else {
                  pcVar15 = s_Failed_to_make_z_buffer__1004562c;
                }
              }
              else {
                pcVar15 = s_Unable_to_find_an_acceptable_z_b_100454e8;
              }
            }
          }
          else {
            puVar7 = auStack_5e0 + 5;
            for (iVar3 = 0x1f; iVar3 != 0; iVar3 = iVar3 + -1) {
              *puVar7 = 0;
              puVar7 = puVar7 + 1;
            }
            auStack_5e0[5] = 0x7c;
            auStack_5e0[6] = 1;
            auStack_568[1] = 0x200;
            lVar4 = (*DAT_10166738->lpVtbl->DeleteViewport)(DAT_10166738,auStack_5e0 + 5);
            if (lVar4 == 0) {
              puVar7 = auStack_5e0 + 3;
              for (iVar3 = 0x1f; iVar3 != 0; iVar3 = iVar3 + -1) {
                *puVar7 = 0;
                puVar7 = puVar7 + 1;
              }
              auStack_5e0[5] = *(undefined4 *)(in_stack_0000001c + 0x198);
              auStack_5e0[8] = 0;
              auStack_5e0[6] = *(undefined4 *)(in_stack_0000001c + 0x194);
              uStack_56c = DAT_1016676c | 0x2000;
              auStack_5e0[3] = 0x7c;
              auStack_5e0[4] = 7;
              ppIVar16 = &DAT_10166740;
              lVar4 = (*DAT_10166738->lpVtbl->DeleteViewport)(DAT_10166738,auStack_5e0 + 3);
              if (lVar4 == 0) {
                DAT_10166744 = DAT_10166740;
                lVar4 = (*DAT_10166738->lpVtbl->GetStats)(DAT_10166738,(void *)0x0);
                if (lVar4 == 0) {
                  flags = *(ulong *)(in_stack_0000001c + 0x1a4);
                  n = 0;
                  fvf = 0x1001fb12;
                  verts = DAT_10167230;
                  (**(code **)(*DAT_10167230 + 0x20))();
                  (*DAT_1016673c->lpVtbl->DrawPrimitive)
                            (DAT_1016673c,(D3DPRIMITIVETYPE)DAT_10167230,fvf,verts,n,flags);
                }
                goto LAB_1001fb24;
              }
              pcVar15 = s_Failed_to_make_rendering_surface_10045648;
            }
            else {
LAB_1001fa64:
              pcVar15 = s_Unable_to_create_a_primary_surfa_10045698;
            }
          }
        }
        else {
          pcVar15 = s_QueryInterface_IID_IDirect3D3__f_100456dc;
        }
      }
      else {
        pcVar15 = s_SetCooperativeLevel_failed__10045734;
      }
    }
    else {
      pcVar15 = s_Unable_to_get_IDirectDraw4_inter_1004575c;
    }
  }
  else {
    pcVar15 = s_DirectDrawCreate_failed__10045784;
  }
LAB_100202d3:
  DebugPrint(1,(byte *)pcVar15,ppIVar16);
LAB_100202dd:
  FUN_1001a0a0();
  return 0;
}

