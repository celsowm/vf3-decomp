// Read-only probe: for each address in env VF3_PROBE (comma-separated hex),
// print the containing function, its body, noreturn flag, and the flow of the
// instruction at that address (what Ghidra thinks the call/branch does).
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.*;

public class Vf3Probe extends GhidraScript {
    public void run() throws Exception {
        String spec = System.getenv("VF3_PROBE");
        if (spec == null) { println("VF3_PROBE not set"); return; }
        Listing listing = currentProgram.getListing();
        FunctionManager fm = currentProgram.getFunctionManager();
        for (String s : spec.split(",")) {
            Address a = toAddr(Long.parseLong(s.trim(), 16));
            Function f = fm.getFunctionContaining(a);
            println("== " + a + " fn=" + (f == null ? "none" : f.getEntryPoint()
                + " body=" + f.getBody().getNumAddresses() + " noreturn=" + f.hasNoReturn()));
            if (f != null) {
                for (AddressRange r : f.getBody().getAddressRanges()) {
                    println("   range " + r.getMinAddress() + ".." + r.getMaxAddress());
                }
            }
            Instruction ins = listing.getInstructionAt(a);
            if (ins != null) {
                println("   insn " + ins + " flow=" + ins.getFlowType());
                for (Reference ref : ins.getReferencesFrom()) {
                    println("   ref " + ref.getToAddress() + " " + ref.getReferenceType());
                }
                Instruction nxt = listing.getInstructionAfter(a);
                println("   next " + (nxt == null ? "none" : nxt.getAddress() + " " + nxt));
            } else {
                println("   no instruction at address");
            }
        }
    }
}
