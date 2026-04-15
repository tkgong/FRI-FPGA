# 2026-03-26T20:19:30.214974400
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/ntt_small.cpp", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-E/hls_component/hls_config.cfg")

cfg.set_value(key="part", value="xcku9p-ffve900-2-e")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/ntt_small.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-E/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-E\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/math.cpp", "../src/math.h", "../src/fiat_shamir.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/inv_offsets.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp", "../src/twiddles_N.h", "../src/twiddles_N1.h", "../src/twiddles_N2.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp"])

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

