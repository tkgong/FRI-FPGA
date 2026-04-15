# 2026-03-25T16:47:06.452268800
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-E/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="12ns")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="15ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(key="part", value="xcku11p-ffva1156-2-e")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

