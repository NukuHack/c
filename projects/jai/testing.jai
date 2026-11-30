#import "Basic";
#import "Random";
#import "Math";
#import "Compiler";
#import "POSIX";

/*
#import "Lib1";
Lib2 :: #import "Lib2";
a: proc1();      // call proc "proc1()" from Lib1
b: Lib2.proc1(); // call proc "proc1()" from Lib2
// Or you can exclude proc1 from being visible when imported from Lib1 like this:
Lib1 :: #import "Lib1";
using,except(proc1) Lib1;
module :: #import, file "module1/module.jai"; // This can be useful to avoid name-conflicts.
// To load a directory from a module, use #import, dir:
module :: #import, dir "files/directory";
*/

/*
// TestModule
#import "Basic";
#module_parameters(VERBOSE := false); // (1)

#run {
    if VERBOSE {
        print("The module is in VERBOSE mode\n");
    } else {
        print("The module is in NON_VERBOSE mode\n");
    }
}

// other module

#import "TestModule" (VERBOSE=true); // (1)
main :: () {}

 */

/*
#scope_file: all code that follows is private to the file; code is NOT exposed via import/load #scope_export: restores public scope; code is exposed via import/load
#scope_module: all code that follows is private to the module
*/

main :: () {
    print("Hello, Sailor!\n"); // => Hello, Sailor!
{
    MASS_EARTH0 : float : 5.97219e24;  // (1) in kg
    MASS_EARTH :: 5.97219e24;          // (2)
    COMP_CALC  :: #run (234 * 15);      // (2B)
    MASS_MARS :: MASS_EARTH * 0.15;  // (3)
    print("The earth mass is %\n", MASS_EARTH); // => The earth mass is 5972189887017193070000000
    print("I was computed at compile time: %\n", COMP_CALC);  // => I was computed at compile time: 3510
    // MASS_EARTH = 5.98e24; // => (4) Error: Attempt to assign to a constant.
    print("Earth isConstant % -> type % \n", is_constant(MASS_EARTH), type_of(MASS_EARTH));
    print("calc: % ; string: %\n", is_constant(COMP_CALC), is_constant("Hello"));    // => true
}

{
    // Case 1: full type declaration and initialization: 
    counter : int = 100;
    print("counter: %\n", counter);   // => 100
    // Case 2: only type declaration, no explicit initialization 
    // in this case the variables have a default value of zero:
    counter2 : int;   
    print("counter2: %\n", counter2);       // => 0
    first_name2 : string;   
    print("first_name2: %\n", first_name2); // => ""
    // change default value afterwards:
    first_name2 = "Jon";
    print("first_name2: %\n", first_name2); // => "Jon"
    // Case 3: only initialization (the compiler infers the type):
    first_name3 := "Jon";    // a string
    print("first_name3 is of type %, value %.\n", type_of(first_name3), first_name3);
    // Case 4: uninitialized declaration (no default value is given):
    counter3 : int = ---; // as string this is a segfault
    print("counter3 contains the value %\n", counter3); // => 31525674139189348
    // char literal
    ch := #char "1";     // (2) Inferred as s64. f has the value of the ASCII character '1'
    print("ch is % and has type %\n", ch, type_of(ch));
    bch := cast(u8) ch;
    bch = xx ch;
    foo: u8 = xx ifx bch > 30 then #char "." else #char "#";
    varv: void;
    print("varv is %\n", varv); // (2B) => varv is void
}

{
    // compound assignment is NOT allowed:
    // n1, m1: u8; n1 = m1 = 13; // (2) => Error
    n2, m2 : u8 = 12, 13;   // (3) Full declaration and initialization: 	
    print("% %\n", n2, m2); // => 12 13
    n3, m3 := 12, 13;
    p, q, r := 4;  
    print("% % %\n", p, q, r); // => 4 4 4
    n ,m := 7, 42;
    print("n is % and m is %\n", n, m);
    print("m is %2 and n is %1\n", n, m);
    hel\ lo := 5;
    print("%\n", hello);
}

{
    print("Καλημέρα κόσμε!\n 你好！\n こんにちは 世界!\n !ہیلو ، دنیا\n ສະ​ບາຍ​ດີ​ຊາວ​ໂລກ\n 👋🌍❗ \n \u03C0\n");  // => π
    print("Error\n", to_standard_error = true);
}

    // seeding it explicitly
    rnd := random_seed(current_time_monotonic().low); 

{
    print("\nA random integer: %\n", random_get()); // => 15685560710023859762
    print("A random float between 0 and 1: %\n", random_get_zero_to_one()); // => 0.571844
    print("A random float between 0 and 100: %\n", random_get_within_range(0, 100)); // =>  29.475393
}

{
    // Apollo time:
    now := current_time_consensus();  // (1)
    print("Now in Apollo Time: %\n", now);

    calendar_utc := to_calendar(now, .UTC);
    print("Calendar UTC in data structure form: %\n", calendar_utc);

    s := calendar_to_string(calendar_utc); // (2)
    print("Date in UTC is:   %\n", s);

    calendar_local := to_calendar(now, .LOCAL);
    s = calendar_to_string(calendar_local);
    print("Date in Local is: %\n", s);

    year := calendar_local.year;
    month := calendar_local.month_starting_at_0 + 1;
    day := calendar_local.day_of_month_starting_at_0 + 1;
    print("[Date \"%1.%2.%3\"]\n", formatInt(year, minimum_digits=4), formatInt(month, minimum_digits=2), formatInt(day, minimum_digits=2));
}

{
    // Apollo time:    
    start := current_time_monotonic();              // (3)
    sleep_milliseconds(100);
    end := current_time_monotonic();
    duration :=  end - start; // (3B)
    // duration := operator - (current_time_monotonic(), start); // (3C)
    print("Sleep 100 ms Apollo took %\n",  duration); 
    // =>  {109085200000000, 0}
    print("%\n",  to_float64_seconds(duration) * 1000 ); 
    // This is 109,0852 ms
}

{
    /*
    alloc :: (size: s64, allocator: Allocator = .{}) -> *void;
    free :: (memory: *void, allocator: Allocator = .{});
    realloc :: (memory: *void, size: s64, old_size: s64, allocator: Allocator = .{}) -> *void;
    */
    a := New(int);
    defer free(a);            // (1)
    print("% -> %\n", a, << a); // => 0
    << a = 5; /* <var>.* is the same as << <var> */
    print("new val : %\n", << a); // => 5

    n1 := cast(*int) alloc(size_of(int));  // (2) - on heap
    defer free(n1);             // (3)
}

if 0 {
    for 1..5 print("Number % - ", it);              // (1)
    print("\n");
    for number: 1..5 print("Number % - ", number);  // (2)
    print("\n");
    for < i: 5..0 { // (4) => 5 4 3 2 1 0
        print("% - ", i); 
    }
    x := 0;
    while cond := x < 6 {   // (4)
        defer x += 1;
        if x == 3 break cond;
        print("%, ", x);
    } // => 0, 1, 2,
}


{
    start_time := seconds_since_init();
    defer {
        elapsed := seconds_since_init() - start_time;
        print("Factorial 20 took % ms\n", elapsed * 1000);
    }
    print("Factorial 20 is %\n", factorial(20));
}


    bob : Person;
if 1 {
    bob.name = "Robert";
    bob.age = 42;
    bob.location.x = 64.14;
    bob.location.y = -21.92; 
} else { // these are the same
    bob = Person.{"Robert", 42, Vector2.{64.13, -21.92}};
}
    pat1 : Patient;        // (1B)
    pat1.name = bob.name; // (2)
    pat1.disease = "Bronchitis";
    print("Patient is: %\n", pat1);

    {
        using pat1; // (3)
        // using pat1: Patient;  // (4)
        print("Patient has name: %\n", name); // => Patient has name: Johnson
    }

if 0 {
    print("% contains the following values:\n", Direction);
    for enum_values_as_s64(Direction) {         // (1)
        print("\t%: %\n", it, cast(Direction) it);
    }

    pinfo := type_info(Person); // type is Type_Info_Struct
    print("The struct has name: %\n", pinfo.name);

    print("%", type_info(Any).type); // => ANY
    // => The struct has name: Person
    print("Person notes: %\n", type_info(Person).notes); // (2B)
    // => Person notes: ["Version9"]

    for pinfo.members {       // (3)
        print("% - ", it.name);  
        print("% - ", << it.type);
        print("% - ", (<< it.type).type);   
        print("% - ", type_to_string(it.type));   
        print("% - ", (<< it.type).runtime_size);  
        print("% - ", it.offset_in_bytes);
        print("% - ", it.notes);  // (4)
        print("% - \n", it.flags);  
    }
    print("\n");
    member, offset := get_field(pinfo, "age");  // (5)
    print("info age field: % and has offset %\n", << member, offset);
    print("\n");

    o: Obj;
    // o.set_x(100); // Not allowed: Error: Not enough arguments: Wanted 2, got 1
    Obj.set_x(*o, 100);
    print("o is %\n", o); // => o is {100}


    // Checking whether a struct uses Vector3 with #as
    print("Other uses #as with Vector3: %\n", uses_type_as(Other, Vector3));
    print("Thing1 uses #as with Vector3: %\n", uses_type_as(Thing1, Vector3));

    tie := cast(*Type_Info) type_info(Other);  // (3)
    if is_subclass_of(tie, "Person") {
        print("Other is a subclass of Person\n");
    } else {
         print("Other is NOT a subclass of Person\n"); 
    }

    info_procedure := cast(*Type_Info_Procedure) type_info(type_of(factorial)); // (1)
    print("% (", info_procedure.info.type); // => PROCEDURE  // (2)
    for info_procedure.argument_types { // (3)
        print("% - ", << it); 
        if it_index != info_procedure.argument_types.count-1 then print(", ");
    } // => ({INTEGER, 8} - , {INTEGER, 8} -
    print(") -> ");
    for info_procedure.return_types { // (4)
        print("% - ", << it); 
        if it_index != info_procedure.return_types.count-1 then print(", ");
    } // => ) -> {INTEGER, 8}
    print("\n");
}


    /*
    file, success :=  file_open("temp_dir/file1.txt",  for_writing=true, keep_existing_content=true);
    if !success {      // (1)
        print("Could not open file temp_dir/file1.txt for writing.\n");
        return;
    }
    */
{
    f, g := swap_any(1, 2);
    print("% %\n", f, g); // => 2 1


    s := 3; 
    b := (s : int) -> int {         // (3)
       if s == {
            case 2; return 1;
            case 3; return 2;
            case 4; {
                // do some stuff
            }
        }
   }(s);                            // (3B)
   print("b is %\n", b);  // => b is 2

    print("The main name is: %\n", #procedure_name());
}



}

factorial :: (n: s64 = 4) -> s64 {
    if n <= 1 return 1;
    return n * #this(n - 1);
}

proc :: (var: bool = false) -> a: int = 100, b: int = 200 #must {  // (1) multi retur values - must use it, otherwise warn
  if var == true then
    return; 
  else
    return 1_000_000;
}

swap_any :: (x: Any, y: Any) -> (Any, Any) {  // (2)
    return y, x;
}

println :: inline (arg: Any = null) {                 // (1)
    print("%\n", arg); // print knows the type of arg
}
println :: inline (msg: string, args: ..Any) {  // (2)
    print(msg, ..args);
    print("\n");
}

perlin :: (p: Vector2) -> Vector2 {
    p_ := p; // p *= 2.;  // => Error
    p_ *= 2;
    return p_;
}

Direction :: enum {
    EAST;  
    NORTH; 
    WEST;  
    SOUTH; 
}

Person :: struct @Version9 { // (1)
    name      : string;
    age       : int;
    location  : Vector2;  @NoSerialize  // (2)
}
/*
using,except(length) -> everything other than length
using,only(w, y) -> only w and y

Employee :: struct {    // (2)
    using #as p: Person;
    profession: string;
}
    b : Person;
    e : Employee;
    b = e; // (3) Implicit cast from Employee to Person
*/
Patient :: struct {
    using pe: Person;      // (1)
    disease: string;   
}
Thing1 :: struct {
    using #as v: Vector3;
    name: string;
}

Other :: struct {
    y:           float;
    temperature: float64;
    time:        Apollo_Time;
    x:           float;
    using #as p: Person;
}

/*
In certain cases you might not need all this type info, and/or you want to reduce the size of the executable. There are some directives available that help you do just that:

#type_info_none : a struct with that directive will have no runtime type info, example: NoThing :: struct #type_info_none { ... }
#type_info_procedures_are_void_pointers : in structs that have this directive, procedures do not retain their info at runtime.

The same can also be done with compiler flags like this:

#run compiler_set_type_info_flags(NoThing, .NO_TYPE_INFO);
#run compiler_set_type_info_flags(Bundle_B, .PROCEDURES_ARE_VOID_POINTERS);

*/

uses_type_as :: (T: Type, inf: Type) -> bool {    // (6)
    ti := cast(*Type_Info) T;
    if ti.type != .STRUCT return false;

    tis := cast(*Type_Info_Struct) ti;
    for tis.members {
        if !(it.flags & .AS)             continue;
        if it.type != type_info(inf) continue;
        // We found a relevant member!
        return true;
    }
    return false;
}

/*
test_local :: (x: int) { /*... */}
test_local_inline :: inline (x:int) { /*...*/ }

main :: () {
  test_local(1);        // (1) test_local called as function
  inline test_local(1); // (2) code of test_local is inlined

  test_local_inline(2); // (3) code of test_local_inline is inlined
  no_inline test_local_inline(2); // (4) not inlined
}
*/

// default values:
Vector2_Def :: struct {
  x : float = 1;
  y : float = 4;
}
Vector3_T :: struct {
    x, y, z: float;
}

Obj :: struct {
  x: int;
  set_x :: (obj: *Obj, x: int) {
    obj.x = x;
  }
}


// https://github.com/Ivo-Balbaert/The_Way_to_Jai/blob/main/book/18A_Arrays.md




