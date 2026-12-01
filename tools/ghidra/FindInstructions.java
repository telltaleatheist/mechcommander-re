// Lists every instruction whose mnemonic is in the given set, as Ghidra disassembled it (so data inside .text,
// such as switch tables, doesn't count), and every instruction that writes to an address inside .text.
// Output TSV: address, function, mnemonic, the instruction.
// Usage (headless): -process MCX.EXE -readOnly -noanalysis -postScript FindInstructions.java <out.tsv> <MNEM,MNEM,...>
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.Reference;
import java.io.PrintWriter;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Set;

public class FindInstructions extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        Set<String> want = new HashSet<>(Arrays.asList(args[1].toUpperCase().split(",")));
        MemoryBlock text = currentProgram.getMemory().getBlock(".text");
        int n = 0;
        try (PrintWriter out = new PrintWriter(args[0])) {
            out.println("address\tfunction\tmnemonic\tinstruction");
            for (Instruction ins : currentProgram.getListing().getInstructions(true)) {
                String m = ins.getMnemonicString().toUpperCase();
                boolean writesText = false;
                for (Reference r : ins.getReferencesFrom()) {
                    if (r.getReferenceType() == RefType.WRITE && text.contains(r.getToAddress())) writesText = true;
                }
                if (!want.contains(m) && !writesText) continue;
                Address a = ins.getAddress();
                Function f = getFunctionContaining(a);
                out.println(String.format("0x%08x", a.getOffset()) + "\t" + (f == null ? "" : f.getName(true)) + "\t"
                    + (writesText ? "WRITE-TO-CODE" : m) + "\t" + ins);
                n++;
            }
        }
        println("FindInstructions: " + n + " instructions");
    }
}
