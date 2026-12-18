// ChooseTextureFormats @ 10022d50
// callees: FUN_10022cd0@10022cd0 DebugPrint@1001aab0 FUN_10037e40@10037e40 FUN_10031630@10031630 FUN_1001aa60@1001aa60 FindTextureFormat@10023750 FUN_10023a80@10023a80 FUN_10037f00@10037f00 FUN_100237d0@100237d0 __ftol@10037fcc

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4 ChooseTextureFormats(void)

{
  undefined **ppuVar1;
  undefined *puVar2;
  undefined4 *puVar3;
  undefined **ppuVar4;
  uint uVar5;
  longlong lVar6;
  IDirect3DDevice3 *pIVar7;
  undefined1 auStack_de [2];
  undefined4 auStack_dc [22];
  undefined4 uStack_84;
  uint local_80;
  undefined4 uStack_7c;
  undefined4 uStack_78;
  undefined4 uStack_74;
  undefined4 uStack_70;
  undefined4 uStack_6c;
  undefined4 uStack_68;
  undefined4 uStack_64;
  undefined4 uStack_60;
  undefined4 uStack_5c;
  undefined4 uStack_58;
  undefined4 uStack_54;
  undefined4 uStack_50;
  undefined4 uStack_4c;
  undefined4 uStack_48;
  undefined4 uStack_44;
  undefined4 uStack_40;
  undefined4 uStack_3c;
  undefined4 uStack_38;
  undefined4 uStack_34;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;
  undefined4 uStack_24;
  undefined4 uStack_20;
  undefined4 uStack_1c;
  undefined4 uStack_18;
  undefined4 uStack_14;
  undefined4 uStack_10;
  
  DAT_10167400 = (undefined *)0x0;
  DAT_10167404 = (undefined *)0x0;
  DAT_10167408 = (undefined *)0x0;
  DAT_1016740c = (undefined *)0x0;
  DAT_10167410 = (undefined *)0x0;
  PTR_LOOP_10045c70 = (undefined *)&PTR_LOOP_10045c70;
  PTR_LOOP_10045c74 = (undefined *)&PTR_LOOP_10045c70;
  DAT_10167380 = 0;
  PTR_LOOP_10045c84 = (undefined *)&PTR_LOOP_10045c84;
  PTR_LOOP_10045c88 = (undefined *)&PTR_LOOP_10045c84;
  DAT_10167384 = 0;
  _DAT_10167388 = 0;
  PTR_LOOP_10045c90 = (undefined *)&PTR_LOOP_10045c90;
  PTR_LOOP_10045c94 = (undefined *)&PTR_LOOP_10045c90;
  DAT_10167398 = 0;
  DAT_10167394 = 0;
  DAT_10167390 = 0;
  DAT_10045c80 = 0;
  puVar3 = &DAT_101673d0;
  _DAT_1016738c = 0;
  do {
    *puVar3 = puVar3;
    puVar3[1] = puVar3;
    puVar3 = puVar3 + 3;
  } while (puVar3 < &DAT_10167400);
  FUN_10037e40(&DAT_101673a0,0x4c,0x40);
  DAT_10167424 = 1;
  uVar5 = 0;
  do {
    uStack_7c = 0;
    local_80 = uVar5;
    lVar6 = __ftol();
    (&DAT_10167414)[uVar5] = (char)lVar6;
    uVar5 = uVar5 + 1;
  } while (uVar5 < 0x10);
  pIVar7 = g_D3DDevice;
  (*g_D3DDevice->lpVtbl->EnumTextureFormats)(g_D3DDevice,&LAB_10023290,(void *)0x0);
  DAT_10167400 = FindTextureFormat((int)(auStack_de + -0xe),4);
  uStack_84 = 8;
  local_80 = 8;
  uStack_7c = 8;
  uStack_78 = 8;
  uStack_24 = 8;
  uStack_74 = 1;
  uStack_70 = 0x20000;
  uStack_6c = 5;
  uStack_68 = 5;
  uStack_64 = 5;
  uStack_60 = 1;
  uStack_5c = 1;
  uStack_58 = 0x20000;
  uStack_54 = 5;
  uStack_50 = 6;
  uStack_4c = 5;
  uStack_48 = 0;
  uStack_44 = 0x40;
  uStack_40 = 0x20000;
  uStack_3c = 4;
  uStack_38 = 4;
  uStack_34 = 4;
  uStack_30 = 4;
  uStack_2c = 1;
  uStack_28 = 0x20000;
  uStack_20 = 3;
  uStack_1c = 3;
  uStack_18 = 2;
  uStack_14 = 1;
  uStack_10 = 0x20000;
  if (DAT_10167200 == 0) {
    puVar3 = &uStack_84;
    uVar5 = 5;
  }
  else {
    puVar3 = (undefined4 *)(auStack_de + -0xe);
    uVar5 = 2;
  }
  DAT_10167404 = FindTextureFormat((int)puVar3,uVar5);
  DAT_10167410 = FindTextureFormat((int)(auStack_de + -0xe),4);
  DAT_1016740c = FindTextureFormat((int)(auStack_de + -0xe),3);
  DAT_10167408 = (undefined *)0x0;
  ppuVar4 = (undefined **)PTR_LOOP_10045c74;
  if ((undefined **)PTR_LOOP_10045c74 != &PTR_LOOP_10045c70) {
    do {
      puVar2 = ppuVar4[2];
      if ((puVar2[0x10] & 0x20) != 0) {
        if (puVar2 != (undefined *)0x0) {
          DAT_10167408 = puVar2;
          (**(code **)(g_RenderStruct + 0x20))(s_Selected_8_bit_texture_format__10045ccc);
          goto LAB_1002313b;
        }
        break;
      }
      ppuVar1 = ppuVar4 + 1;
      ppuVar4 = (undefined **)*ppuVar1;
    } while ((undefined **)*ppuVar1 != &PTR_LOOP_10045c70);
  }
  (**(code **)(g_RenderStruct + 0x20))(s_Couldn_t_find_suitable_8_bit_tex_10045d3c);
LAB_1002313b:
  if (DAT_10167410 == (undefined *)0x0) {
    DebugPrint(0,(byte *)s_Warning__device_not_lightmap_cap_10045d14,pIVar7);
    DAT_10167218 = 0;
  }
  if (DAT_10167400 == (undefined *)0x0) {
    if (DAT_10167404 == (undefined *)0x0) {
      DebugPrint(1,(byte *)s_Couldn_t_find_a_usable_texture_f_10045cec,pIVar7);
      if (DAT_10167424 != 0) {
        FUN_10023a80();
        FUN_10037f00(0x101673a0);
        DAT_10167390 = 0;
        ppuVar4 = (undefined **)PTR_LOOP_10045c88;
        while (ppuVar4 != &PTR_LOOP_10045c84) {
          ppuVar1 = ppuVar4 + 2;
          ppuVar4 = (undefined **)ppuVar4[1];
          FUN_100237d0(*ppuVar1);
        }
        PTR_LOOP_10045c84 = (undefined *)&PTR_LOOP_10045c84;
        PTR_LOOP_10045c88 = (undefined *)&PTR_LOOP_10045c84;
        DAT_10045c80 = 0;
        ppuVar4 = (undefined **)PTR_LOOP_10045c74;
        while (ppuVar4 != &PTR_LOOP_10045c70) {
          ppuVar1 = ppuVar4 + 2;
          ppuVar4 = (undefined **)ppuVar4[1];
          FUN_1001aa60(*ppuVar1);
        }
        DAT_10167424 = 0;
        PTR_LOOP_10045c70 = (undefined *)&PTR_LOOP_10045c70;
        PTR_LOOP_10045c74 = (undefined *)&PTR_LOOP_10045c70;
        DAT_10167400 = (undefined *)0x0;
        DAT_10167404 = (undefined *)0x0;
        DAT_10167408 = (undefined *)0x0;
        DAT_1016740c = (undefined *)0x0;
        DAT_10167410 = (undefined *)0x0;
      }
      return 0;
    }
    DAT_10167400 = DAT_10167404;
  }
  if (DAT_10167404 == (undefined *)0x0) {
    DAT_10167404 = DAT_10167400;
  }
  FUN_10022cd0();
  FUN_10031630();
  return 1;
}

