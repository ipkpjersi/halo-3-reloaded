// One ordinary weapon fire event at a time. Preserve the sequence of field
// calls with a 32-bit cell per scalar. No real bit packing or vector codecs.
struct c_bitstream {
    int m_data_size_alignment;
    unsigned char *data;
    long size,pos;
    void set_data(unsigned char *p,long n) { data=p; size=n; pos=0; }
    void begin_writing() {}
    void begin_reading() {}
    void finish_writing(int) {}
    void finish_reading() {}
    bool error_occurred() { return false; }
    long get_space_used_in_bytes() { return pos; }
    void write_integer(const char *,int i,int) {
        assert(pos+4<=size); std::memcpy(data+pos,&i,4); pos+=4;
    }
    void write_bool(const char *s,bool b) { write_integer(s,b,1); }
    void write_value_internal(unsigned long i,int bits) { write_integer("",i,bits); }
    int read_integer(const char *,int) {
        assert(pos+4<=size); int i; std::memcpy(&i,data+pos,4); pos+=4; return i;
    }
    bool read_bool(const char *s) { return read_integer(s,1)!=0; }
};
int position_bits_requested, releases;
void simulation_gamestate_index_decode(c_bitstream *p,long *v) {
    long id=p->read_integer("",16); *v=(id<<16)|p->read_integer("",11);
}
void simulation_write_definition_index(const char *s,c_bitstream *p,long i) { p->write_integer(s,i,32); }
long simulation_read_definition_index(const char *s,c_bitstream *p) { return p->read_integer(s,32); }
void replication_entity_index_encode(c_bitstream *p,long i) { p->write_integer("",i,32); }
void replication_entity_index_decode(c_bitstream *p,long *i) { *i=p->read_integer("",32); }
void simulation_write_quantized_node_space_position(c_bitstream *p,const real_point3d *point,int,int bits) {
    position_bits_requested=bits;
    assert(point->y==0 && point->z==0 && point->x==int(point->x));
    p->write_integer("",int(point->x),bits);
}
void simulation_read_quantized_node_space_position(c_bitstream *p,real_point3d *point,int,int bits) {
    assert(position_bits_requested==bits); point->x=float(p->read_integer("",bits));
}
void predicted_aim_assist_encode(c_bitstream *p,const s_player_predicted_aim_assist *a) {
    p->write_integer("",a->target,32);
}
bool predicted_aim_assist_decode(c_bitstream *p,s_player_predicted_aim_assist *a) {
    a->target=p->read_integer("",32); return true;
}
void aim_assist_targeting_encode(c_bitstream *p,const s_aim_assist_targeting_result *a) {
    p->write_integer("",a->target_object_index,32);
}
bool aim_assist_targeting_decode(c_bitstream *p,s_aim_assist_targeting_result *a) {
    a->target_object_index=p->read_integer("",32); return true;
}
long bitstream_encode_unit_vector(const real_vector3d *v) { return int(v->i); }
void bitstream_decode_unit_vector(long i,real_vector3d *v) { v->i=float(i); }

using c_simulation_event_definition=c_simulation_weapon_fire_event_definition;
struct c_simulation_type_collection {
    c_simulation_event_definition *get_event_definition(e_simulation_event_type type) {
        assert(type==_simulation_event_type_weapon_fire); return &receiver;
    }
} types;
c_simulation_type_collection *simulation_get_type_collection() { return &types; }
c_simulation_type_collection *simulation_world_get_type_collection() { return &types; }
c_simulation_world *simulation_get_world() { return &world; }
enum { _simulation_queue_element_type_event, k_simulation_event_type_count };
struct s_simulation_queue_decoded_event_data {
    e_simulation_event_type event_type;
    long reference_count,references[2];
    alignas(s_simulation_weapon_fire_event_data) unsigned char payload[1024];
    long payload_size;
};
struct s_simulation_queue_element { long data_size; unsigned char data[1024]; } element;
void c_simulation_world::simulation_queue_allocate(int,long n,s_simulation_queue_element **out) {
    assert(n>0 && n<=1024);
    if (!input.allocation_failure) { element.data_size=n; *out=&element; }
}
void c_simulation_world::simulation_queue_enqueue(s_simulation_queue_element *e) {
    assert(e==&element); ++seen.queued;
}
extern "C" void simulation_queue_event_insert(long,long,const long *,long,void *);
struct s_replication_allocation_block { long block_size; void *block_data; };
void network_heap_free_block(void *) { ++releases; }
