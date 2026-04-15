# 2026-03-26T22:53:43.546859100
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

