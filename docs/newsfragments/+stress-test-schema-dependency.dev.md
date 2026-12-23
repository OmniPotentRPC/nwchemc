`test_nwchem_stress` depends on the generated schema headers, so an embed build with `-Dwith_tests=true` no longer compiles it before they exist.
