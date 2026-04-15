# 2026-01-16T14:37:33.913400900
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

cfg = client.get_config_file(path="/d:/FASTAR/FAST/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="syn.top", value="ntt")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

vitis.dispose()

