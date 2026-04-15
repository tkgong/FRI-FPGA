# 2026-01-17T21:38:33.841723600
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

