# 2026-03-26T17:19:40.625298800
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

