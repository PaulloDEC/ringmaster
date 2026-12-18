// Pass_PolyGrids_b @ 1002d990
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980

void Pass_PolyGrids_b(void)

{
  undefined *puVar1;
  undefined4 *puVar2;
  code *pcVar3;
  
  if (cv_DrawPolyGrids != 0) {
    pcVar3 = FUN_1002c1f0;
    puVar2 = &DAT_10166108;
    puVar1 = FUN_100374b0();
    VisList_ForEach(puVar1 + 0x318,(int)puVar2,pcVar3);
  }
  return;
}

