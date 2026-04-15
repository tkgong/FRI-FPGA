# 2026-03-22T14:50:02.675844
import vitis

client = vitis.create_client()
client.set_workspace(path="128bit")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["./src/defs.cpp", "./src/defs.h", "./src/eval.cpp", "./src/eval.h", "./src/fold.cpp", "./src/fold.h", "./src/math.cpp", "./src/math.h"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/hls_component/hls_config.cfg")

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

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\128bit\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["./src/defs.cpp", "./src/defs.h", "./src/eval.cpp", "./src/eval.h", "./src/fold.cpp", "./src/fold.h", "./src/math.cpp", "./src/math.h", "./src/fiat_shamir.cpp", "./src/fiat_shamir.h", "./src/fri.cpp", "./src/fri.h", "./src/fri_top.cpp", "./src/fri_top.h", "./src/hash.cpp", "./src/hash.h", "./src/merkle.cpp", "./src/merkle.h", "./src/sha3.cpp", "./src/sha3.h", "./src/sha3.hpp"])

cfg.set_values(key="syn.file", values=["./src/defs.cpp", "./src/defs.h", "./src/eval.cpp", "./src/eval.h", "./src/fold.cpp", "./src/fold.h", "./src/math.cpp", "./src/math.h", "./src/fiat_shamir.cpp", "./src/fiat_shamir.h", "./src/fri.cpp", "./src/fri.h", "./src/fri_top.cpp", "./src/fri_top.h", "./src/hash.cpp", "./src/hash.h", "./src/merkle.cpp", "./src/merkle.h", "./src/sha3.cpp", "./src/sha3.h", "./src/sha3.hpp"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_commit")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="10ns")

cfg.set_value(section="hls", key="clock_uncertainty", value="10%")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(key="part", value="xcvu37p-fsvh2892-2-e")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="7ns")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

