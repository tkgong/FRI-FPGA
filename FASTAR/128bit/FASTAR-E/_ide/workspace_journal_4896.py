# 2026-01-15T19:48:42.208373
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FASTAR\FAST\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["./defs.cpp", "./defs.h", "./eval.cpp", "./eval.h", "./fiat_shamir.cpp", "./fiat_shamir.h", "./fold.cpp", "./fold.h", "./fri.cpp", "./fri.h", "./fri_top.cpp", "./fri_top.h", "./hash.cpp", "./hash.h", "./inv_offsets.h", "./math.cpp", "./math.h", "./merkle.cpp", "./merkle.h", "./ntt_small.cpp", "./ntt_small.h", "./sha3.cpp", "./sha3.h", "./sha3.hpp", "./twiddles_N.h", "./twiddles_N1.h", "./twiddles_N2.h"])

cfg = client.get_config_file(path="/d:/FASTAR/FAST/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(key="part", value="xcku5p-ffvd900-1-e")

comp.run(operation="SYNTHESIS")

