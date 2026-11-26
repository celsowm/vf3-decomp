// Read-only w.r.t. the image: sets CALL_RETURN flow overrides on every jsr/bsr
// (Ghidra's SH4 spec makes computed jsr a call terminator, so bodies stop after
// its delay slot), then recreates every baseline function from its entry and
// writes the body ranges to VF3_OUT/function_body_ranges_callreturn.csv.
// Env: VF3_ENTRIES = frozen funcs CSV (entry,size,name), VF3_OUT = output dir.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.address.AddressSet;
import java.io.*;
import java.util.*;
import ghidra.program.disassemble.Disassembler;

public class Vf3CallReturnFix extends GhidraScript {
    public void run() throws Exception {
        String entries = System.getenv("VF3_ENTRIES");
        String out = System.getenv("VF3_OUT");
        Listing listing = currentProgram.getListing();
        int set = 0, rounds = 0, reached = 0;
        Disassembler dis0 = Disassembler.getDisassembler(currentProgram, monitor, null);
        while (true) {
            // every call needs the override, and each return point has to be
            // disassembled by hand; newly reached code has calls of its own
            List<Address> pending = new ArrayList<>();
            for (Instruction ins : listing.getInstructions(true)) {
                String mn = ins.getMnemonicString().toLowerCase();
                if (mn.equals("jsr") || mn.equals("bsr") || mn.equals("bsrf")) {
                    if (ins.getFlowOverride() != FlowOverride.CALL_RETURN) {
                        ins.setFlowOverride(FlowOverride.CALL_RETURN);
                        set++;
                    }
                    Address r = ins.getAddress().add(4);
                    if (listing.getInstructionAt(r) == null) pending.add(r);
                }
            }
            if (pending.isEmpty()) break;
            int before = reached;
            for (Address r : pending) {
                if (listing.getInstructionAt(r) != null) continue;
                AddressSet got = dis0.disassemble(r, null, true);
                if (got != null && !got.isEmpty()) reached++;
            }
            rounds++;
            println("round " + rounds + ": pending " + pending.size() + " reached " + (reached - before));
            if (reached == before || rounds > 60) break;
        }
        println("return points disassembled: " + reached + ", overrides set: " + set);
        List<Address> ents = new ArrayList<>();
        try (BufferedReader br = new BufferedReader(new FileReader(entries))) {
            String line = br.readLine();
            while ((line = br.readLine()) != null) {
                String hex = line.split(",")[0].trim();
                ents.add(toAddr(Long.parseLong(hex, 16) | 0x8C000000L));
            }
        }
        FunctionManager fm = currentProgram.getFunctionManager();
        Disassembler dis = Disassembler.getDisassembler(currentProgram, monitor, null);
        int dd = 0;
        for (Address a : ents) {
            // re-disassemble from the entry following the (now CALL_RETURN) flows
            AddressSet done = dis.disassemble(a, null, true);
            if (done != null && !done.isEmpty()) dd++;
        }
        println("disassembled from " + dd + " entries");
        for (Address a : ents) {
            Function f = fm.getFunctionAt(a);
            if (f != null) fm.removeFunction(a);
            new CreateFunctionCmd(a).applyTo(currentProgram);
        }
        println("recreated " + ents.size() + " functions");
        try (PrintWriter csv = new PrintWriter(new File(out, "function_body_ranges_callreturn.csv"))) {
            csv.println("entry,start,end");
            for (Function f : fm.getFunctions(true)) {
                for (AddressRange r : f.getBody().getAddressRanges()) {
                    csv.println(f.getEntryPoint() + "," + r.getMinAddress() + "," +
                        Long.toHexString(r.getMaxAddress().getOffset() + 1));
                }
            }
        }
        println("export done");
    }
}
