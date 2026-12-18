// DrawTranslucentWorldModels @ 10030ce0
// callees: VisList_ForEach@10035980 FUN_100374b0@100374b0

void DrawTranslucentWorldModels(void)

{
  undefined *puVar1;
  undefined4 *puVar2;
  code *pcVar3;
  
  pcVar3 = DrawTranslucentWorldModels_b;
  puVar2 = &DAT_10166108;
  puVar1 = FUN_100374b0();
  VisList_ForEach(puVar1 + 0x2b8,(int)puVar2,pcVar3);
  return;
}

