# 2026-03-23T14:49:02.401015700
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h"])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/hash.cpp", "../src/hash.h"])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/hash.cpp", "../src/hash.h", "../src/eval.cpp", "../src/eval.h"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-M/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="ntt")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/hash.cpp", "../src/hash.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/hash.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/eval.cpp", "../src/eval.h", "../src/sha3.hpp", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/sha3.cpp", "../src/sha3.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

vitis.dispose()

