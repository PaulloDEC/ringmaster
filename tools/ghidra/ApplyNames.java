// Apply names, console-variable labels and Direct3D 6 types. Args: names.tsv cvars.tsv d3d6.h
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.util.cparser.C.CParser;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.nio.file.*;
import java.util.*;

public class ApplyNames extends GhidraScript {
    void label(Address a, String name) throws Exception {
        SymbolTable st = currentProgram.getSymbolTable();
        Symbol s = st.getPrimarySymbol(a);
        if (s != null && s.getSource() != SourceType.DEFAULT && s.getSymbolType() != SymbolType.FUNCTION) {
            st.createLabel(a, name, SourceType.USER_DEFINED);
        } else if (s != null && s.getSymbolType() != SymbolType.FUNCTION) {
            s.setName(name, SourceType.USER_DEFINED);
        } else {
            st.createLabel(a, name, SourceType.USER_DEFINED).setPrimary();
        }
    }

    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        FunctionManager fm = currentProgram.getFunctionManager();
        int nf = 0, nl = 0;
        for (String l : Files.readAllLines(Paths.get(a[0]))) {
            if (l.isBlank() || l.startsWith("#")) continue;
            String[] p = l.split("\t");
            Address ad = toAddr(Long.decode(p[0]));
            if (p[2].equals("f")) {
                Function f = fm.getFunctionAt(ad);
                if (f == null) {
                    Function c = fm.getFunctionContaining(ad);
                    if (c != null) { println("INSIDE " + p[0] + " " + p[1] + " in " + c.getName()); label(ad, p[1]); nl++; continue; }
                    disassemble(ad);
                    new CreateFunctionCmd(ad).applyTo(currentProgram, monitor);
                    f = fm.getFunctionAt(ad);
                }
                if (f == null) { println("NOFUNC " + p[0]); continue; }
                f.setName(p[1], SourceType.USER_DEFINED); nf++;
            } else { label(ad, p[1]); nl++; }
        }
        int nc = 0;
        if (a.length > 1) for (String l : Files.readAllLines(Paths.get(a[1]))) {
            String[] p = l.split("\t");
            long ip = Long.decode(p[2]), fp = Long.decode(p[3]);
            if (ip != 0) { label(toAddr(ip), "cv_" + p[1]); nc++; }
            if (fp != 0) { label(toAddr(fp), "cv_" + p[1]); nc++; }
        }
        // Direct3D 6 types
        if (a.length < 3) { println("ApplyNames functions " + nf + " labels " + nl); return; }
        DataTypeManager dtm = currentProgram.getDataTypeManager();
        CParser cp = new CParser(dtm, true, null);
        cp.parse(Files.newInputStream(Paths.get(a[2])));
        DataType dev = null;
        for (DataType t : cp.getComposites().values()) if (t.getName().equals("IDirect3DDevice3")) dev = t;
        if (dev == null) dev = dtm.getDataType(new CategoryPath("/d3d6.h"), "IDirect3DDevice3");
        if (dev == null) {
            Iterator<DataType> it = dtm.getAllDataTypes();
            while (it.hasNext()) { DataType t = it.next(); if (t.getName().equals("IDirect3DDevice3") && t instanceof Structure) dev = t; }
        }
        println("dev type " + (dev == null ? "null" : dev.getPathName()));
        if (dev != null) {
            Address g = toAddr(0x1016722cL);
            clearListing(g, g.add(3));
            createData(g, new PointerDataType(dev));
        }
        println("ApplyNames functions " + nf + " labels " + nl + " cvars " + nc);
    }
}
