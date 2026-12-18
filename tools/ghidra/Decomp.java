// Decompile functions to text files. Args: outDir addr[,addr...] | @listfile
// Also writes callees per function. Reference use only.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class Decomp extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        File out = new File(a[0]);
        out.mkdirs();
        List<String> addrs = new ArrayList<>();
        for (int i = 1; i < a.length; i++) {
            if (a[i].startsWith("@")) {
                for (String l : Files.readAllLines(Paths.get(a[i].substring(1)))) {
                    l = l.trim();
                    if (!l.isEmpty() && !l.startsWith("#")) addrs.add(l.split("\\s+")[0]);
                }
            } else if (a[i].equals("ALL")) {
                for (Function f : currentProgram.getFunctionManager().getFunctions(true))
                    addrs.add("0x" + f.getEntryPoint().toString());
            } else addrs.addAll(Arrays.asList(a[i].split(",")));
        }
        DecompInterface di = new DecompInterface();
        DecompileOptions opt = new DecompileOptions();
        di.setOptions(opt);
        di.toggleCCode(true);
        di.openProgram(currentProgram);
        FunctionManager fm = currentProgram.getFunctionManager();
        for (String s : addrs) {
            Address ad = toAddr(Long.decode(s));
            Function f = fm.getFunctionContaining(ad);
            if (f == null) {
                new CreateFunctionCmd(ad).applyTo(currentProgram, monitor);
                f = fm.getFunctionAt(ad);
            }
            if (f == null) { println("NOFUNC " + s); continue; }
            DecompileResults r = di.decompileFunction(f, 120, monitor);
            StringBuilder sb = new StringBuilder();
            sb.append("// ").append(f.getName()).append(" @ ").append(f.getEntryPoint()).append("\n");
            sb.append("// callees:");
            for (Function c : f.getCalledFunctions(monitor)) sb.append(" ").append(c.getName()).append("@").append(c.getEntryPoint());
            sb.append("\n");
            if (r.decompileCompleted()) sb.append(r.getDecompiledFunction().getC());
            else sb.append("// FAILED: ").append(r.getErrorMessage());
            String fn = String.format("%s_%s.c", f.getEntryPoint().toString(), f.getName());
            Files.writeString(new File(out, fn).toPath(), sb.toString());
            println("OK " + fn);
        }
        di.dispose();
    }
}
