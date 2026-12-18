// Pass_PolygonDecals @ 1002ba70
// callees: FUN_10037ff3@10037ff3 FUN_10009490@10009490 FUN_10009910@10009910 FUN_1000a7e0@1000a7e0 FUN_10009d90@10009d90 OutputDebugStringA@EXTERNAL:00000006 FUN_100096d0@100096d0 FUN_10009fd0@10009fd0 FUN_10023f30@10023f30 FUN_10009b50@10009b50 FUN_1000db70@1000db70 FUN_10009250@10009250

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void Pass_PolygonDecals(void)

{
  float fVar1;
  undefined4 *puVar2;
  undefined4 *puVar3;
  float *pfVar4;
  int iVar5;
  float *pfVar6;
  float *pfVar7;
  int iVar8;
  ulong uVar9;
  ulong uVar10;
  float *local_89c;
  ulong local_898;
  int local_894;
  undefined1 local_890;
  undefined1 local_88f;
  undefined1 local_88e;
  undefined1 local_88d;
  int *local_88c;
  undefined1 local_887;
  undefined1 local_886;
  undefined1 local_885;
  int local_884;
  CHAR local_880 [256];
  float local_780 [4];
  undefined1 local_770 [8];
  float local_768 [474];
  
  local_884 = 0;
  if (0 < DAT_101218b8) {
    local_88c = &DAT_101208b8;
    do {
      iVar5 = *local_88c;
      iVar8 = *(int *)(iVar5 + 0x108);
      if (iVar8 == 0) {
        FUN_10037ff3(local_880,(byte *)s_Bad_Texture___p_100440d0,0);
        OutputDebugStringA(local_880);
      }
      else {
        puVar2 = *(undefined4 **)(iVar8 + 0x10);
        if (puVar2 == (undefined4 *)0x0) {
LAB_1002bb17:
          puVar3 = FUN_10023f30(iVar8,DAT_10167228,0);
          if (puVar3 == (undefined4 *)0x0) goto LAB_1002bd86;
        }
        else {
          puVar3 = puVar2;
          do {
            if (*(char *)((int)puVar3 + 0x41) == (char)DAT_10167228) {
              if (puVar3 != (undefined4 *)0x0) {
                if (puVar3 != (undefined4 *)(&DAT_10167394)[DAT_10167228]) goto LAB_1002bb2b;
                goto LAB_1002bb34;
              }
              break;
            }
            puVar3 = (undefined4 *)puVar3[0x12];
          } while (puVar3 != (undefined4 *)0x0);
          if (puVar2 == (undefined4 *)0x0) goto LAB_1002bb17;
          puVar3 = FUN_10023f30(iVar8,DAT_10167228,1);
          if (puVar3 == (undefined4 *)0x0) goto LAB_1002bd86;
          puVar3[0x12] = puVar2[0x12];
          puVar2[0x12] = puVar3;
        }
LAB_1002bb2b:
        FUN_1000a7e0(puVar3);
LAB_1002bb34:
        local_898 = *(ulong *)(iVar5 + 0x100);
        if (0 < (int)local_898) {
          iVar8 = iVar5 - (int)(local_780 + 2);
          pfVar4 = (float *)(iVar5 + 4);
          pfVar6 = local_780 + 2;
          uVar9 = local_898;
          do {
            pfVar7 = pfVar6 + 8;
            uVar9 = uVar9 - 1;
            fVar1 = 1.0 / (_DAT_10166298 * *pfVar4 +
                           _DAT_10166294 * *(float *)(iVar8 + (int)pfVar6) +
                           _DAT_1016629c * pfVar4[1] + _DAT_101662a0);
            pfVar6[-2] = (DAT_10166268 * *pfVar4 +
                          DAT_10166264 * *(float *)(iVar8 + -0x20 + (int)pfVar7) +
                          _DAT_1016626c * pfVar4[1] + _DAT_10166270) * fVar1;
            pfVar6[-1] = (_DAT_1016627c * pfVar4[1] +
                          _DAT_10166278 * *pfVar4 +
                          _DAT_10166274 * *(float *)(iVar8 + -0x20 + (int)pfVar7) + _DAT_10166280) *
                         fVar1;
            *pfVar6 = (_DAT_10166284 * *(float *)(iVar8 + -0x20 + (int)pfVar7) +
                       _DAT_1016628c * pfVar4[1] + _DAT_10166288 * *pfVar4 + _DAT_10166290) * fVar1;
            pfVar6[1] = fVar1;
            *(undefined1 *)((int)pfVar6 + 10) = *(undefined1 *)((int)pfVar4 + 0xe);
            *(undefined1 *)((int)pfVar6 + 9) = *(undefined1 *)((int)pfVar4 + 0xd);
            *(undefined1 *)(pfVar6 + 2) = *(undefined1 *)(pfVar4 + 3);
            *(undefined1 *)((int)pfVar6 + 0xb) = *(undefined1 *)((int)pfVar4 + 0xf);
            fVar1 = pfVar4[6];
            pfVar6[4] = pfVar4[5];
            pfVar6[5] = fVar1;
            pfVar4 = pfVar4 + 8;
            pfVar6 = pfVar7;
          } while (uVar9 != 0);
        }
        local_89c = local_780;
        local_894 = DAT_101665f4;
        iVar5 = FUN_10009250(&local_886,(int *)&local_89c,(int *)&local_898,&local_894);
        if (((((iVar5 != 0) &&
              (iVar5 = FUN_10009490(&local_887,(int *)&local_89c,(int *)&local_898,&local_894),
              iVar5 != 0)) &&
             (iVar5 = FUN_100096d0(&local_88f,(int *)&local_89c,(int *)&local_898,&local_894),
             iVar5 != 0)) &&
            ((iVar5 = FUN_10009910(&local_88e,(int *)&local_89c,(int *)&local_898,&local_894),
             iVar5 != 0 &&
             (iVar5 = FUN_10009b50(&local_885,(int *)&local_89c,(int *)&local_898,&local_894),
             iVar5 != 0)))) &&
           ((iVar5 = FUN_10009d90(&local_88d,(int *)&local_89c,(int *)&local_898,&local_894),
            iVar5 != 0 &&
            ((DAT_10166560 != 1 ||
             (iVar5 = FUN_10009fd0(&local_890,(int *)&local_89c,(int *)&local_898,&local_894),
             iVar5 != 0)))))) {
          uVar9 = local_898;
          pfVar4 = local_89c;
          if (local_898 != 0) {
            pfVar6 = local_89c;
            uVar10 = local_898;
            do {
              FUN_1000db70(pfVar6,0x10166108);
              pfVar6 = pfVar6 + 8;
              uVar10 = uVar10 - 1;
            } while (uVar10 != 0);
          }
          (*g_D3DDevice->lpVtbl->DrawPrimitive)
                    (g_D3DDevice,D3DPT_TRIANGLEFAN,0x1c4,pfVar4,uVar9,0x1c);
        }
      }
LAB_1002bd86:
      local_884 = local_884 + 1;
      local_88c = local_88c + 1;
    } while (local_884 < DAT_101218b8);
  }
  return;
}

