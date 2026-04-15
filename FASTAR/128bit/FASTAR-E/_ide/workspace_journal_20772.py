# 2026-02-24T16:54:57.793051600
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

vitis.dispose()

