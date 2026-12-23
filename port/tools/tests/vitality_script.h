// Adapter between the script's nested object view and the damage code's flat view.
// The script ABI is not exercised. Keep one backing object per synthetic unit.
struct unit_datum { s_damage_object_datum &object; } units[] = {{objects[0]},{objects[1]}};
auto object_get_and_verify_type(long i,unsigned long) {
    assert(i == 0 || i == 1);
    return &units[i];
}
using s_destroy_routine_response = s_damage_response_data;
void object_set_shield_depleted(long i,bool depleted,const s_damage_owner *owner) {
    assert(owner == damage_owner_unknown());
    ::object_set_shield_depleted(i,depleted);
}

struct hs_value { long long_value; float real_value; } args[3];
struct hs_function_definition { int formal_parameter_count; int formal_parameters; } def{3,0};
const hs_function_definition *hs_function_table[] = {&def};
bool ready;
int returns;
auto hs_arguments_evaluate(long,int count,int,bool) {
    assert(count == 3);
    return ready ? args : nullptr;
}
auto hs_macro_function_evaluate(short,long,bool) { return ready ? args : nullptr; }
void hs_return(long,long value) { assert(value == 0); ++returns; }

long unit_scripting_list_iterator_new(long list,long *cursor) {
    *cursor = 0;
    return list == NONE ? NONE : 0;
}
long object_list_get_next(long,long *cursor) {
    return ++*cursor == 1 ? 1 : NONE;
}
