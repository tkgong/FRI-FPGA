import os

# --- Configuration ---
DOMAIN_SIZE = 2**20
N1 = 1024
N2 = 1024
MODULUS = 2**64 - 2**32 + 1 

def write_full_header(filename, var_name, values):
    with open(filename, "w") as f:
        # 1. The Include you requested
        f.write('#include "ap_int.h"\n\n')
        
        # 2. The Array Declaration
        # We let the compiler deduce size '[]' to avoid macro dependency issues
        f.write(f'static const ap_uint<128> {var_name}[] = {{\n')
        
        # 3. The Data with explicit constructors
        for val in values:
            f.write(f'    ap_uint<128>("{val:x}", 16),\n')
            
        # 4. Closing brace
        f.write('};\n')

def generate_dummy_data(size):
    return [i % MODULUS for i in range(size)]

# --- Generate Files ---
print("Generating full header files...")

write_full_header("twiddles_N.h",  "twiddles_N",  generate_dummy_data(DOMAIN_SIZE))
write_full_header("twiddles_N1.h", "twiddles_N1", generate_dummy_data(N1 // 2))
write_full_header("twiddles_N2.h", "twiddles_N2", generate_dummy_data(N2 // 2))
write_full_header("inv_offsets.h", "inv_offsets", generate_dummy_data(DOMAIN_SIZE))

print("Done. Files now contain the full array declaration.")