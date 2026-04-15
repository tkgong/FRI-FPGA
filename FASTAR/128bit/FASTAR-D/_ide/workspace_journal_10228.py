# 2026-03-27T17:18:01.143852500
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

