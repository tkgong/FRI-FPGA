# 2026-03-26T16:11:10.519031500
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.h", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.h", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-E/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fp254_mul")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

