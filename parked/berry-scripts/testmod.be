import global
m = module("testmod")
m.setup = def (x)
    print("FUNC LLAMADA\n")
end
return m
