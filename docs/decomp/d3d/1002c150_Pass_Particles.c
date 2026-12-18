// Pass_Particles @ 1002c150
// callees: FUN_100374b0@100374b0 VisList_ForEach@10035980

void Pass_Particles(void)

{
  undefined *puVar1;
  
  if (cv_DrawParticles != 0) {
    puVar1 = FUN_100374b0();
    VisList_ForEach(puVar1 + 0x3b8,0x10166108,&LAB_1002c070);
  }
  return;
}

