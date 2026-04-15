# 2026-03-27T19:25:01.442137700
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

cfg = client.get_config_file(path="/d:/FRI-FPGA/FASTAR/128bit/FASTAR-D/hls_component/hls_config.cfg")

cfg.set_value(key="part", value="xcvu37p-fsvh2892-2-e")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

