// Completes what Ghidra's PE loader takes from the exe's CodeView debug information. The loader applies the public
// names (and the demangler their signatures), but not the line tables and not every address. This script, run
// after analysis: makes a function at every code address the debug information knows, labels the ones that have
// no name yet, and adds "Source: file:line (object)" to each function's plate comment.
// Input: the TSV from `python3 -I tools/analysis/exeinfo.py symbols` (va, kind, name, file, line, library, object).
// Usage (headless): -process MCX.EXE -postScript ApplyDebugInfo.java <symbols.tsv>
import ghidra.app.cmd.label.DemanglerCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;
import java.io.File;
import java.nio.file.Files;
import java.util.HashSet;
import java.util.Set;

public class ApplyDebugInfo extends GhidraScript {
    private boolean hasImportedName(Address a) {
        // Any name not made up by Ghidra (FUN_..., LAB_...) means the loader or the demangler already named it.
        for (Symbol s : currentProgram.getSymbolTable().getSymbols(a)) {
            if (s.getSource() != SourceType.DEFAULT) return true;
        }
        return false;
    }

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        Set<Address> done = new HashSet<>();
        int labels = 0, functions = 0, comments = 0, failed = 0;
        for (String line : Files.readAllLines(new File(args[0]).toPath())) {
            String[] f = line.split("\t", -1);
            if (f.length < 7) continue;
            Address a = toAddr(Long.parseLong(f[0], 16));
            String kind = f[1], name = f[2], file = f[3], ln = f[4], obj = f[6];
            // Names with control characters (the import libraries' \x7f...NULL_THUNK_DATA) can't be Ghidra labels.
            if (!name.isEmpty() && name.chars().allMatch(c -> c > 32 && c < 127) && !hasImportedName(a)) {
                try {
                    if (createLabel(a, name, true, SourceType.IMPORTED) != null) labels++;
                } catch (Exception e) {
                    failed++;
                }
            }
            if (kind.equals("D") || !done.add(a)) continue;
            if (getInstructionAt(a) == null) disassemble(a);
            if (getFunctionAt(a) == null) {
                if (createFunction(a, null) != null) functions++;
                else { println("ApplyDebugInfo: no function at " + a + " " + name); failed++; }
            }
            String plate = getPlateComment(a);
            if (plate == null || !plate.contains("Source: ")) {
                String where = "Source: " + (file.isEmpty() ? "" : file + (ln.isEmpty() ? "" : ":" + ln) + " ") + "(" + obj + ")";
                setPlateComment(a, plate == null ? where : plate + "\n" + where);
                comments++;
            }
        }
        // Names added here come after the demangler analyzer ran: demangle every primary name still mangled.
        int demangled = 0;
        for (Symbol s : currentProgram.getSymbolTable().getDefinedSymbols()) {
            if (monitor.isCancelled()) break;
            if (!s.isPrimary() || !s.getName().startsWith("?")) continue;
            if (new DemanglerCmd(s.getAddress(), s.getName()).applyTo(currentProgram, monitor)) demangled++;
        }
        println("ApplyDebugInfo: demangled " + demangled + " names");
        analyzeChanges(currentProgram);
        println("ApplyDebugInfo: " + labels + " labels added, " + functions + " functions created, " + comments
            + " source comments, " + failed + " failed");
    }
}
