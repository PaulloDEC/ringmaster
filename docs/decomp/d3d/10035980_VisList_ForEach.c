// VisList_ForEach @ 10035980
// callees:

void __thiscall VisList_ForEach(void *this,int param_1,undefined *param_2)

{
  int iVar1;
  uint uVar2;
  
  uVar2 = 0;
  if (*(int *)((int)this + 4) != 0) {
    do {
      iVar1 = *(int *)(*(int *)this + uVar2 * 4);
      if ((*(uint *)(iVar1 + 0x28) & 1) == 0) {
        if ((*(int *)(param_1 + 0x454) != 0) && ((*(uint *)(iVar1 + 0x28) & 0x400) != 0)) {
LAB_100359c5:
          (*(code *)param_2)(param_1,iVar1);
        }
      }
      else if ((*(int *)(param_1 + 0x454) == 0) || ((*(byte *)(iVar1 + 0x2c) & 8) == 0))
      goto LAB_100359c5;
      uVar2 = uVar2 + 1;
    } while (uVar2 < *(uint *)((int)this + 4));
  }
  return;
}

