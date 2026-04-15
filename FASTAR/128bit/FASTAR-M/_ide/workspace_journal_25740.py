# 2026-03-22T21:17:07.104936700
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/hls_config.cfg", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt.cpp", "../src/ntt.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/FASTAR-M/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\FASTAR-M\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt.cpp", "../src/ntt.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt.cpp", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

vitis.dispose()

