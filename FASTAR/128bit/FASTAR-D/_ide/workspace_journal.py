# 2026-04-11T18:05:18.857324800
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

