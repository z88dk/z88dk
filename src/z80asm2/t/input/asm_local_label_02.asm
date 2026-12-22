global1:
@local1:
    jr @local2
@local2:
    jr @local1
global2:
    jr global1@local1
@local1:    
    defb @local2-@local1
    defw @local2-@local1
@local2:
defgroup { g1 = @local2-@local1 }
defvars @local2-@local1 { v1 ds.b @local2-@local1 }
