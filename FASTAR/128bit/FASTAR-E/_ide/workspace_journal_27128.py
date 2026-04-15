# 2026-01-17T20:41:22.902201600
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.get_component(name="hls_component")
comp.run(operation="PACKAGE")

comp.run(operation="IMPLEMENTATION")

