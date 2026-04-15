# 2026-01-16T15:53:25.802047600
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

cfg = client.get_config_file(path="/d:/FASTAR/FAST/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="fri_commit")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(key="part", value="xcku9p-ffve900-2-i")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

