// The large texture in flash (BENCH_TEXTURE_FILE: ../tools/make_texture.py)
    .section .rodata.bench_texture, "a"
    .global bench_texture
    .balign 16
bench_texture:
    .incbin BENCH_TEXTURE_FILE
