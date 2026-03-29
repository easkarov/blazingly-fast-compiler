var f_1: int = 1;
var f_2: int = 1;
var n: int = 8;
var f_res: int = 1;
var i: int = 3;
while (i < n+1){
    f_res = f_1 + f_2;
    f_1 = f_2;
    f_2 = f_res;
    i = i + 1;
}
print(f_res);
