define V 7
define EMPTY
define A B
define B A
define P Q V
define Q V
define ID(x) x
define ALIAS ID
define LOOP(x) LOOP(x)
define WRAP(x) x+x
define TWICE V,V
define FIRST SECOND
define SECOND(x) FIRST(x)
defb V,V
defb EMPTY,EMPTY
defb A,A
defb P,P
defb ID(1),ID(2)
defb ALIAS(3),ALIAS(4)
defb LOOP(5),LOOP(6)
defb WRAP(V),V,WRAP(V)
defb TWICE,TWICE
defb FIRST(8),FIRST(9)
defb ID(9)
