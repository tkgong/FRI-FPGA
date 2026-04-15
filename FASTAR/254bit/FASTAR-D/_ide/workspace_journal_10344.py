# 2026-03-22T21:44:19.331395800
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

comp = client.create_hls_component(name = "hls_component",cfg_file = ["hls_config.cfg"],template = "empty_hls_component")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-D\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/merkle.cpp", "../src/merkle.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-D/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="ntt")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="D:\FRI-FPGA\FASTAR\254bit\FASTAR-D\hls_component\hls_config.cfg")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/merkle.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri.cpp", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

cfg.set_values(key="syn.file", values=["../src/defs.cpp", "../src/defs.h", "../src/eval.cpp", "../src/eval.h", "../src/fiat_shamir.cpp", "../src/fiat_shamir.h", "../src/fold.cpp", "../src/fold.h", "../src/fri_top.cpp", "../src/fri_top.h", "../src/hash.cpp", "../src/hash.h", "../src/math.cpp", "../src/math.h", "../src/sha3.cpp", "../src/sha3.h", "../src/sha3.hpp"])

cfg.set_values(key="syn.blackbox.file", values=[])

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/254bit/FASTAR-D/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock_uncertainty", value="10%")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="10ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="8ns")

cfg.set_value(section="hls", key="clock_uncertainty", value="1ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="7ns")

cfg.set_value(section="hls", key="clock_uncertainty", value="")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock_uncertainty", value="1ns")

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

