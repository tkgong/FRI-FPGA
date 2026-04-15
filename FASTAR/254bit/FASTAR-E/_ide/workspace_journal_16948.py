# 2026-04-11T17:11:45.141598500
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

