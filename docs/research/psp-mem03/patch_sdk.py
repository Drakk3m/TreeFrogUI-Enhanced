from hashlib import sha256
from pathlib import Path
source = Path("original.so").read_bytes()
assert sha256(source).hexdigest() == "8d53324d6685c674efde4514fb4a03ba192910d6b02118f060ff6560d780c433"
offset = 0xda924
# a0 receives the original filename (s2). Use the normalized filename
# (s1), already used by av_strdup and av_strlcpy in this same function.
assert source[offset:offset+4] == bytes.fromhex("25204002")
patched = source[:offset] + bytes.fromhex("25202002") + source[offset+4:]
Path("isolated/libavformat.so.58").write_bytes(patched)
