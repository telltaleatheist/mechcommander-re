// Brings the structures of generated headers into the program at their offsets and sizes, each header in its own
// category (/debug-types.h, ...): docs/debug-types.h (the exe's own debug information, tools/analysis/cvtypes.py)
// and docs/game-types.h (the game classes' fields, tools/analysis/class_fields.py). Each structure then stands in
// for the demangler's empty placeholder of the same name (or of the C spelling, _pane for PANE), so every signature,
// `this` and variable that used the placeholder gets the real fields. A placeholder that already has a body (a
// Windows type from Ghidra's archives) is left alone. The headers' format: `struct Name {  // <size> bytes`, then
// one field per line ending `// +0x<offset>`; lines without an offset (padding) are skipped. Safe to rerun.
// Usage (headless): -process MCX.EXE -noanalysis -postScript ApplyTypes.java <header.h> [<header.h> ...]
import ghidra.app.script.GhidraScript;
import ghidra.program.model.data.*;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class ApplyTypes extends GhidraScript {
    static final Pattern HEAD = Pattern.compile("^struct (\\w+) \\{\\s*// (0x[0-9a-fA-F]+|\\d+) bytes");
    static final Pattern FIELD = Pattern.compile(
        "^\\s+((?:struct )?[\\w ]+?)\\s*(\\*?)\\s*(\\w+)(?:\\[(\\d+)\\])?;\\s*// \\+0x([0-9a-f]+)");

    Map<String, Structure> made = new HashMap<>();

    DataType base(String t, DataTypeManager dtm) {
        switch (t) {
            case "unsigned char": return UnsignedCharDataType.dataType;
            case "char": case "signed char": return CharDataType.dataType;
            case "unsigned short": return UnsignedShortDataType.dataType;
            case "short": return ShortDataType.dataType;
            case "unsigned long": return UnsignedLongDataType.dataType;
            case "long": return LongDataType.dataType;
            case "unsigned int": return UnsignedIntegerDataType.dataType;
            case "int": return IntegerDataType.dataType;
            case "float": return FloatDataType.dataType;
            case "double": return DoubleDataType.dataType;
            case "void": return VoidDataType.dataType;
        }
        if (t.startsWith("struct ") && made.containsKey(t.substring(7))) return made.get(t.substring(7));
        throw new IllegalArgumentException("debug-types.h: unknown type " + t);
    }

    @Override
    protected void run() throws Exception {
        for (String header : getScriptArgs()) apply(header);
    }

    void apply(String header) throws Exception {
        DataTypeManager dtm = currentProgram.getDataTypeManager();
        CategoryPath cat = new CategoryPath("/" + Paths.get(header).getFileName());
        List<String> lines = Files.readAllLines(Paths.get(header));
        List<Structure> order = new ArrayList<>();
        made.clear();
        Structure cur = null;
        for (String ln : lines) {
            Matcher h = HEAD.matcher(ln);
            if (h.find()) {
                cur = new StructureDataType(cat, h.group(1), Integer.decode(h.group(2)), dtm);
                made.put(h.group(1), cur);
                order.add(cur);
                continue;
            }
            if (cur == null) continue;
            if (ln.startsWith("};")) { cur = null; continue; }
            Matcher f = FIELD.matcher(ln);
            if (!f.find()) continue;
            DataType t = base(f.group(1).trim(), dtm);
            if (!f.group(2).isEmpty()) t = new PointerDataType(t, 4, dtm);
            if (f.group(4) != null) t = new ArrayDataType(t, Integer.parseInt(f.group(4)), t.getLength(), dtm);
            int off = Integer.parseInt(f.group(5), 16);
            cur.replaceAtOffset(off, t, t.getLength(), f.group(3), null);
        }

        // Add them all in one go, so a pointer to an earlier structure resolves to the added one.
        int tx = currentProgram.startTransaction("types from " + header);
        int replaced = 0;
        try {
            Map<String, DataType> added = new HashMap<>();
            for (Structure s : order) {
                DataType d = dtm.resolve(s, DataTypeConflictHandler.REPLACE_HANDLER);
                added.put(s.getName(), d);
                if (d.getLength() != s.getLength()) throw new IllegalStateException(s.getName() + ": size " + d.getLength());
            }
            // The demangler's placeholders: an empty structure named like ours, or with a leading '_' in lower case.
            List<DataType> all = new ArrayList<>();
            for (Iterator<DataType> it = dtm.getAllDataTypes(); it.hasNext();) all.add(it.next());
            for (DataType old : all) {
                if (!(old instanceof Structure) || old.getCategoryPath().equals(cat)) continue;
                Structure os = (Structure) old;
                if (!os.isNotYetDefined() && os.getNumComponents() > 0) continue;
                for (Map.Entry<String, DataType> e : added.entrySet()) {
                    String n = old.getName();
                    if (n.equals(e.getKey()) || n.equals("_" + e.getKey().toLowerCase())) {
                        println("ApplyTypes: " + old.getPathName() + " -> " + e.getValue().getPathName());
                        dtm.replaceDataType(old, e.getValue(), true);
                        replaced++;
                        break;
                    }
                }
            }
        } finally {
            currentProgram.endTransaction(tx, true);
        }
        println("ApplyTypes: " + header + ": " + order.size() + " structures, " + replaced + " placeholders replaced");
    }
}
