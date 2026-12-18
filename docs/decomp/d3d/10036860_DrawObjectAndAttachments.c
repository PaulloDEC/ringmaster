// DrawObjectAndAttachments @ 10036860
// callees:

void __cdecl DrawObjectAndAttachments(int param_1)

{
  int iVar1;
  int iVar2;
  
  (**(code **)(&ObjTypeTable + *(char *)(param_1 + 0x76) * 0x14))(param_1);
  iVar2 = *(int *)(param_1 + 0x3c);
  if (iVar2 != 0) {
    do {
      iVar1 = (*(code *)*g_RenderStruct)(param_1,iVar2);
      if (((iVar1 != 0) && ((*(byte *)(iVar1 + 0x28) & 1) != 0)) &&
         (*(short *)(iVar1 + 0x74) != DAT_10166578)) {
        (**(code **)(&ObjTypeTable + *(char *)(iVar1 + 0x76) * 0x14))(iVar1);
        *(short *)(iVar1 + 0x74) = DAT_10166578;
      }
      iVar2 = *(int *)(iVar2 + 0x24);
    } while (iVar2 != 0);
  }
  return;
}

