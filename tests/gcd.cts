var x: int = 100;
var y: int = 16;
while(x > 0 && y > 0){
    if (x > y){
        x = x % y;
    } else {
        y = y % x;
    }
}
if (x > y){
    print(x);
} else {
    print(y);
}
