// Read-only diagnostic: try to disassemble at each address in VF3_PROBE and
// print the disassembler's own messages (why it refuses), plus the result.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.disassemble.*;

public class Vf3DisasmProbe extends GhidraScript {
    public void run() throws Exception {
        String spec = System.getenv("VF3_PROBE");
        for (String s : spec.split(",")) {
            Address a = toAddr(Long.parseLong(s.trim(), 16));
            Disassembler d = Disassembler.getDisassembler(currentProgram, monitor, null);
            println("== " + a + " before=" + currentProgram.getListing().getInstructionAt(a));
            AddressSet got = d.disassemble(a, null, true);
            println("   result=" + (got == null ? "null" : got.toString())
                + " after=" + currentProgram.getListing().getInstructionAt(a));
            println("   memblock=" + currentProgram.getMemory().getBlock(a));
            println("   prev=" + currentProgram.getListing().getInstructionBefore(a));
            println("   code-before=" + currentProgram.getListing().getCodeUnitContaining(a));
        }
    }
}
