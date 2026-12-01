// Prints what the program holds after import/analysis: function and symbol counts, by source, and samples.
// Usage (headless): -postScript ReportSymbols.java
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SourceType;
import java.util.TreeMap;

public class ReportSymbols extends GhidraScript {
    @Override
    protected void run() throws Exception {
        TreeMap<String, Integer> bySource = new TreeMap<>();
        int n = 0;
        for (Symbol s : currentProgram.getSymbolTable().getAllSymbols(true)) {
            bySource.merge(s.getSource().toString() + " " + s.getSymbolType(), 1, Integer::sum);
            n++;
        }
        println("symbols " + n + " " + bySource);
        int funcs = 0, named = 0, mangled = 0;
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            funcs++;
            if (f.getSymbol().getSource() != SourceType.DEFAULT) named++;
            if (f.getName().startsWith("?")) {
                if (mangled < 5) println("still mangled: " + f.getEntryPoint() + " " + f.getName());
                mangled++;
            }
        }
        println("functions " + funcs + ", named " + named + ", names still mangled " + mangled);
        for (String a : new String[] {"0x0060db20", "0x00758da0", "0x00610be0", "0x0073acd0"}) {
            Function f = getFunctionAt(toAddr(Long.decode(a)));
            println(a + " -> " + (f == null ? "no function" : f.getName(true) + " | " + f.getSignature().getPrototypeString()
                + " | plate: " + getPlateComment(toAddr(Long.decode(a)))));
        }
    }
}
