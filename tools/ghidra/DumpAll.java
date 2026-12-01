// After analysis: makes functions at the code pointers in the data sections (vtables, callback tables) that no
// function holds yet, then decompiles every function into <outdir>/0x<addr>.c and lists them all in
// <outdir>/../functions.tsv (address, name with namespace, signature, size in bytes, how it was found).
// Each function it makes gets "Found by: a data pointer" in its plate comment, so a rerun still knows them.
// Usage (headless, on the existing project): -process MCX.EXE -postScript DumpAll.java <outdir>
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import java.io.File;
import java.io.FileWriter;
import java.io.PrintWriter;
import java.util.TreeSet;

public class DumpAll extends GhidraScript {
    static final String FOUND = "Found by: a data pointer (DumpAll)";

    @Override
    protected void run() throws Exception {
        File outDir = new File(getScriptArgs()[0]);
        outDir.mkdirs();
        MemoryBlock text = currentProgram.getMemory().getBlock(".text");

        // Code pointers in .rdata/.data whose target no function contains: functions reached only through tables.
        TreeSet<Address> fromPointers = new TreeSet<>();
        for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
            if (b == text || !b.isInitialized() || b.getName().equals(".rsrc")) continue;
            for (Address a = b.getStart(); a.add(3).compareTo(b.getEnd()) <= 0; a = a.add(4)) {
                long v = getInt(a) & 0xffffffffL;
                Address t = toAddr(v);
                if (!text.contains(t) || getFunctionContaining(t) != null) continue;
                // A function start: 16-byte aligned, or right after padding or a return (VC6's layout).
                // This keeps stray numbers in data from becoming functions.
                int before = t.equals(text.getStart()) ? 0xcc : text.getByte(t.subtract(1)) & 0xff;
                if (v % 16 != 0 && before != 0xcc && before != 0x90 && before != 0xc3) continue;
                int first = text.getByte(t) & 0xff;
                if (first == 0x90 || first == 0xcc) continue;   // padding between functions, not code
                fromPointers.add(t);
            }
        }
        int created = 0;
        for (Address t : fromPointers) {
            if (getFunctionContaining(t) != null) continue;   // an earlier one may have grown over it
            if (getInstructionAt(t) == null) disassemble(t);
            if (getInstructionAt(t) != null && createFunction(t, null) != null) {
                String plate = getPlateComment(t);
                setPlateComment(t, (plate == null ? "" : plate + "\n") + FOUND);
                created++;
            }
        }
        println("DumpAll: " + fromPointers.size() + " data pointers into .text outside functions, " + created + " functions created");
        if (created > 0) analyzeChanges(currentProgram);
        // Every function made from a data pointer, this run or an earlier one.
        TreeSet<Address> byPointer = new TreeSet<>();
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            String plate = getPlateComment(f.getEntryPoint());
            if (plate != null && plate.contains(FOUND)) byPointer.add(f.getEntryPoint());
        }
        try (PrintWriter p = new PrintWriter(new FileWriter(new File(outDir.getParentFile(), "data-pointer-functions.txt")))) {
            for (Address t : byPointer) p.println(String.format("0x%08x", t.getOffset()));
        }

        DecompInterface dec = new DecompInterface();
        DecompileOptions opts = new DecompileOptions();
        dec.setOptions(opts);
        dec.openProgram(currentProgram);
        int written = 0, failed = 0;
        try (PrintWriter list = new PrintWriter(new FileWriter(new File(outDir.getParentFile(), "functions.tsv")))) {
            list.println("address\tname\tsignature\tbytes\tfound_by");
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                if (monitor.isCancelled()) break;
                if (f.isExternal()) continue;
                Address e = f.getEntryPoint();
                String addr = String.format("0x%08x", e.getOffset());
                String plate = getPlateComment(e);
                String source = null;
                if (plate != null && plate.contains("Source: ")) source = plate.substring(plate.indexOf("Source: ")).split("\n")[0];
                String how = byPointer.contains(e) ? "data-pointer" : source != null ? "debug-info" : "analysis";
                list.println(addr + "\t" + f.getName(true) + "\t" + f.getSignature().getPrototypeString() + "\t"
                    + f.getBody().getNumAddresses() + "\t" + how);
                if (f.isThunk()) continue;
                File out = new File(outDir, addr + ".c");
                DecompileResults r = dec.decompileFunction(f, 120, monitor);
                String body;
                if (r.decompileCompleted()) {
                    body = r.getDecompiledFunction().getC();
                } else {
                    body = "/* decompile failed: " + r.getErrorMessage() + " */\n";
                    failed++;
                }
                try (FileWriter w = new FileWriter(out)) {
                    w.write("// MCX.EXE 2.99.7.2601 @ " + addr + " " + f.getName(true) + "\n");
                    if (source != null) w.write("// " + source + "\n");
                    w.write(body);
                }
                written++;
            }
        }
        dec.dispose();
        println("DumpAll: wrote " + written + " decompilations, " + failed + " failed");
    }
}
