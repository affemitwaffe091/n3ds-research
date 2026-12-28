# Import static research labels into a matching raw expanded image.
# @category N3DS
import hashlib
import json
import os

ghidra = "currentProgram" in globals()
if ghidra:
    from ghidra.program.model.symbol import SourceType
    path = askFile("Select module symbols.tsv", "Open").getAbsolutePath()
    digest = currentProgram.getExecutableSHA256()
    base = currentProgram.getImageBase().getOffset()
else:
    import ida_bytes
    import ida_kernwin
    import ida_name
    import ida_nalt
    path = ida_kernwin.ask_file(False, "*.tsv", "Select module symbols.tsv")
    digest = ida_nalt.retrieve_input_file_sha256().hex()
    base = ida_nalt.get_imagebase()

if not path:
    raise RuntimeError("No map selected")
folder = os.path.dirname(str(path))
module = os.path.basename(folder)
root = os.path.dirname(folder)
with open(os.path.join(root, "builds.json")) as stream:
    build = json.load(stream)[module]
if str(digest).lower() != build["code_sha256"] or base != 0x100000:
    raise ValueError("Expected the matching expanded image at 0x100000")
with open(os.path.join(root, "checksums.json")) as stream:
    expected = json.load(stream)[module + "/symbols.tsv"]
with open(path, "rb") as stream:
    raw = stream.read()
if hashlib.sha256(raw).hexdigest() != expected:
    raise ValueError("Unexpected map bytes. Check file and line endings.")
added = 0
lines = raw.decode("utf-8").splitlines()[1:]
for line in lines:
    addr, name = line.split("\t")[:2]
    ea = int(addr, 16)
    if ghidra:
        location = toAddr(ea)
        if not currentProgram.getMemory().contains(location):
            continue
        old = currentProgram.getSymbolTable().getPrimarySymbol(location)
        if old and old.getSource() != SourceType.DEFAULT:
            continue
        createLabel(location, name, True, SourceType.USER_DEFINED)
        added += 1
    elif ida_bytes.is_loaded(ea) and not ida_bytes.has_user_name(ida_bytes.get_flags(ea)):
        added += int(ida_name.set_name(ea, name, ida_name.SN_CHECK))
print("Added %d of %d labels" % (added, len(lines)))
