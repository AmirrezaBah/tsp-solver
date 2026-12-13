# Benchmark verification

The campaign results in [results.csv](results.csv) cover 252 configurations
on 21 instances, using finite search deadlines. The current implementation
was independently checked against the campaign on the three smallest
instances (att48, berlin52 and pr76): 36 configurations in total.

All 36 reproduced the recorded initial length, final length, accepted move
count and termination status. Execution times were not compared because
they depend on hardware and system load. All 21 original input files were
also checked against the campaign's SHA-256 manifest.

The full campaign can be rerun using the instructions in the main README.
The verification above is a targeted rerun, not a second full campaign.
