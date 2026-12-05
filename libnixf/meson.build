project( 'nixf'
       , ['c', 'cpp']
       , default_options : ['cpp_std=gnu++20']
       , version: 'nightly'
       )

nix_expr = dependency('nix-expr')
nix_flake = dependency('nix-flake')
nlohmann_json = dependency('nlohmann_json')
boost = dependency('boost')
gtest = dependency('gtest')
gtest_main = dependency('gtest_main')

pkgconfig = import('pkgconfig')


subdir('include/nixf/Parse')
subdir('src')
subdir('test')
subdir('tools')
