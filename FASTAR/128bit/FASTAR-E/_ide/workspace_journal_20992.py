# 2026-03-25T20:01:19.819332
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

cfg = client.get_config_file(path="/d:/FASTAR/FAST/hls_component/hls_config.cfg")

cfg.set_value(key="part", value="xcku11p-ffva1156-2-e")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

