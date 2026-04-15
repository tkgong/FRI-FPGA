# 2026-03-27T18:06:04.780247100
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/FASTAR-E/hls_component/hls_config.cfg")

cfg.set_value(key="part", value="xcku9p-ffve900-2-i")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

