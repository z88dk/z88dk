#define cat(a, b) a ## b
#define stringize(x) # x
#define inner cat(x, y)

str1 defm stringize(inner)
str2 defm stringize(cat(x, y))
str3 defm stringize(xy)
