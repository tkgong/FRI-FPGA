# 2026-04-11T16:43:22.128495100
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

