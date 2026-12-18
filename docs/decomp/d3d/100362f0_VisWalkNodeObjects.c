// VisWalkNodeObjects @ 100362f0
// callees: FUN_100368d0@100368d0 FUN_10036630@10036630 DrawObjectAndAttachments@10036860 FUN_10036720@10036720 VisWalkNodeObjects@100362f0 FUN_10036810@10036810

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void __cdecl VisWalkNodeObjects(int param_1)

{
  uint *puVar1;
  float *pfVar2;
  uint uVar3;
  float *pfVar4;
  float fVar5;
  int iVar6;
  int iVar7;
  float *pfVar8;
  int *piVar9;
  short sVar10;
  
  do {
    piVar9 = *(int **)(param_1 + 0x28);
    if ((piVar9 != (int *)0x0) &&
       (DAT_10176910 = (int *)*piVar9, DAT_10176914 = piVar9, DAT_10176910 != piVar9)) {
      sVar10 = DAT_10166578;
      do {
        iVar6 = DAT_10176910[2];
        _DAT_1017690c = iVar6;
        if (*(int *)(iVar6 + 0x13c) != 0) break;
        if ((((_cv_VisInterval != 0.0) || ((*(byte *)(iVar6 + 0x28) & 1) != 0)) &&
            ((uVar3 = *(uint *)(iVar6 + 0x28), (uVar3 & 1) != 0 || ((uVar3 & 0x400) != 0)))) &&
           ((((*(short *)(iVar6 + 0x74) != sVar10 &&
              (*(int *)(&ObjTypeTable + *(char *)(iVar6 + 0x76) * 0x14) != 0)) &&
             (*(char *)(iVar6 + 0x76) != '\a')) && ((uVar3 & 0x1000) == 0)))) {
          *(short *)(iVar6 + 0x74) = sVar10;
          DrawObjectAndAttachments(iVar6);
          piVar9 = DAT_10176914;
          sVar10 = DAT_10166578;
        }
        DAT_10176910 = (int *)*DAT_10176910;
      } while (DAT_10176910 != piVar9);
    }
    if (((**(byte **)(param_1 + 0x2c) & 8) != 0) &&
       (((pfVar4 = *(float **)(param_1 + 8),
         (_DAT_101663c0 * pfVar4[1] + _DAT_101663c4 * pfVar4[2] + _DAT_101663bc * *pfVar4) -
         pfVar4[3] <= 0.0 ||
         ((_DAT_101663cc * pfVar4[1] + _DAT_101663d0 * pfVar4[2] + _DAT_101663c8 * *pfVar4) -
          pfVar4[3] <= 0.0)) ||
        (((_DAT_101663d8 * pfVar4[1] + _DAT_101663dc * pfVar4[2] + _DAT_101663d4 * *pfVar4) -
          pfVar4[3] <= 0.0 ||
         (((_DAT_101663e4 * pfVar4[1] + _DAT_101663e8 * pfVar4[2] + _DAT_101663e0 * *pfVar4) -
           pfVar4[3] <= 0.0 ||
          ((_DAT_101663f0 * pfVar4[1] + _DAT_101663f4 * pfVar4[2] + _DAT_101663ec * *pfVar4) -
           pfVar4[3] <= 0.0)))))))) {
      VisWalkNodeObjects((int)*(byte **)(param_1 + 0x2c));
    }
    pfVar4 = *(float **)(param_1 + 8);
    if (((0.001 < (DAT_1016653c * *pfVar4 + DAT_10166540 * pfVar4[1] + DAT_10166544 * pfVar4[2]) -
                  pfVar4[3]) && (iVar6 = *(int *)(param_1 + 4), iVar6 != 0)) &&
       (DAT_10176908 = iVar6, *(short *)(iVar6 + 0x3e) != DAT_1016671c)) {
      *(short *)(iVar6 + 0x3e) = DAT_1016671c;
      iVar6 = DAT_10176908;
      pfVar8 = (float *)&DAT_101664bc;
      pfVar4 = (float *)(DAT_10176908 + 0x10);
      puVar1 = (uint *)(DAT_10176908 + 0x40);
      pfVar2 = (float *)(DAT_10176908 + 4);
      *puVar1 = 0x3f;
      iVar7 = 0;
      do {
        fVar5 = (*pfVar8 * *(float *)(iVar6 + 8) +
                pfVar8[1] * *(float *)(iVar6 + 0xc) + pfVar8[-1] * *pfVar2) - pfVar8[2];
        if (fVar5 < -*pfVar4) goto LAB_100365f8;
        if (*pfVar4 < fVar5) {
          *puVar1 = *puVar1 & ~(1 << ((byte)iVar7 & 0x1f));
        }
        pfVar8 = pfVar8 + 4;
        iVar7 = iVar7 + 1;
      } while (iVar7 < 6);
      *(short *)(DAT_10176908 + 0x3e) = DAT_1016671c;
      uVar3 = *(uint *)(*(int *)(DAT_10176908 + 0x14) + 0x4c);
      if ((uVar3 & 4) == 0) {
        if (((uVar3 & 0x10) == 0) || (cv_DrawFlat != 0)) {
          if ((*(short *)(*(int *)(DAT_10176908 + 0x14) + 0x58) == 0x7fff) || (DAT_10167220 == 0)) {
            FUN_10036720(&DAT_10176918,DAT_10176908);
          }
          else {
            FUN_10036810(&DAT_10176918,DAT_10176908,&DAT_10166364);
          }
        }
        else {
          FUN_10036630(&DAT_10176918,DAT_10176908);
        }
      }
    }
LAB_100365f8:
    if (((**(byte **)(param_1 + 0x30) & 8) == 0) ||
       (iVar6 = FUN_100368d0(*(float **)(param_1 + 8)), iVar6 != 0)) {
      return;
    }
    param_1 = *(int *)(param_1 + 0x30);
  } while( true );
}

