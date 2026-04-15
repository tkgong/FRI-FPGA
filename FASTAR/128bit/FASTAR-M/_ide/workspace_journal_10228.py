# 2026-03-27T15:44:28.827046100
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/ntt_small.cpp", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/sha3.cpp"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/FASTAR-M/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="ntt")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/sha3.cpp", "../src/fri_top.cpp", "../src/fri_top.h", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/FASTAR-M/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.h", "../src/sha3.hpp", "../src/sha3.cpp", "../src/fri_top.cpp", "../src/fri_top.h", "../src/inv_offsets.h", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h"])

comp.run(operation="SYNTHESIS")

vitis.dispose()

