#define COUNT 3
defvars $4000 {
    v1 ds.b 1
    v2 ds.b COUNT
    v3 ds.w 1
       ds.w 1
}
defvars 0 {
    prev ds.w 1
    next ds.w 1
    data ds.w 1
}
defvars -1 {
    v4 ds.p 1
    v5 ds.q 1
}
