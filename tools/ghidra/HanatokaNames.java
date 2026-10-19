// Applies Hanatoka's names (docs/re/<title>.md, as written by names.py) to a Ghidra program: a function (made if Ghidra
// has none) or a label per address, the description as a plate comment; then the script built-ins, from the
// executable's own table (the name / function pairs around the string "RespawnPlayer"), as SL_<name>.
//
// Arguments: the names file (tab-separated: address, name, description).
// Run by tools/ghidra/README.md's analyzeHeadless command; again after the docs gain names (-process ... -noanalysis).
//@category Hanatoka

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;

public class HanatokaNames extends GhidraScript {

	@Override
	public void run() throws Exception {
		String[] args = getScriptArgs();
		if (args.length < 1) {
			printerr("HanatokaNames: give the names file");
			return;
		}
		int named = 0;
		List<String> lines = Files.readAllLines(Paths.get(args[0]), StandardCharsets.UTF_8);
		for (String line : lines) {
			if (line.isBlank() || line.startsWith("#"))
				continue;
			String[] parts = line.split("\t", 3);
			if (parts.length >= 2 && name(toAddr(parts[0].trim()), parts[1].trim(), parts.length > 2 ? parts[2] : null))
				++named;
		}
		println("HanatokaNames: " + named + " names from " + args[0] + ", " + nameBuiltins() + " built-ins");
	}

	// The built-in table: entry 1 points to "RespawnPlayer" in every branch; pairs while both are addresses
	private int nameBuiltins() throws Exception {
		Address string = find(null, "RespawnPlayer\0".getBytes(StandardCharsets.US_ASCII));
		if (string == null)
			return 0;
		long offset = string.getOffset();
		byte[] pointer = { (byte) offset, (byte) (offset >> 8), (byte) (offset >> 16), (byte) (offset >> 24) };
		Address entry = find(null, pointer);
		if (entry == null)
			return 0;
		Address table = entry.subtract(8);
		int count = 0;
		while (true) {
			Address name = toAddrOrNull(getInt(table.add(count * 8L)));
			Address function = toAddrOrNull(getInt(table.add(count * 8L + 4)));
			if (name == null || function == null || getMemoryBlock(function) == null || !getMemoryBlock(function).isExecute())
				break;
			String text = readString(name);
			name(function, "SL_" + text, "Script built-in '" + text + "' (the table at " + table + ")");
			++count;
		}
		createLabel(table, "sl_builtins", true, SourceType.USER_DEFINED);
		return count;
	}

	private Address toAddrOrNull(int value) {
		Address address = toAddr(Integer.toUnsignedLong(value));
		return (getMemoryBlock(address) != null) ? address : null;
	}

	private String readString(Address address) throws Exception {
		StringBuilder text = new StringBuilder();
		for (int i = 0; i < 256; ++i) {
			byte b = getByte(address.add(i));
			if (b == 0)
				break;
			text.append((char) b);
		}
		return text.toString();
	}

	private boolean name(Address address, String name, String comment) throws Exception {
		MemoryBlock block = getMemoryBlock(address);
		if (block == null) {
			printerr("HanatokaNames: " + address + " (" + name + ") is outside the program");
			return false;
		}
		if (block.isExecute()) {
			Function function = getFunctionAt(address);
			if (function == null) {
				disassemble(address);
				function = createFunction(address, name);
			}
			if (function != null)
				function.setName(name, SourceType.USER_DEFINED);
			else
				createLabel(address, name, true, SourceType.USER_DEFINED);
		} else
			createLabel(address, name, true, SourceType.USER_DEFINED);
		if (comment != null && !comment.isBlank())
			setPlateComment(address, comment);
		return true;
	}
}
