# 2026-01-18T02:47:01.885889
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

