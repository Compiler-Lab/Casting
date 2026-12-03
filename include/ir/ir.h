#pragma once
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace ir {

class Instruction;
class BasicBlock;
class Function;
class Global;
class Module;

enum class Type {
    Void,
    I8,
    I64,
    Ptr,
};

struct Value {
    enum class Kind {
        None,
        VReg,
        Param,
        Imm,
        Global,
        Undef,
    };

    Kind kind = Kind::None;
    Type type = Type::I64;
    int id = -1;
    int64_t imm = 0;
    std::string sym;

    bool is_none() const { return kind == Kind::None; }
    bool is_vreg() const { return kind == Kind::VReg; }

    static Value none() { return {}; }
    static Value vreg(int id, Type ty = Type::I64) { return {Kind::VReg, ty, id, 0, {}}; }
    static Value param(int idx, Type ty = Type::I64) { return {Kind::Param, ty, idx, 0, {}}; }
    static Value imm_val(int64_t val, Type ty = Type::I64) { return {Kind::Imm, ty, -1, val, {}}; }
    static Value global(std::string name) {
        return {Kind::Global, Type::Ptr, -1, 0, std::move(name)};
    }
    static Value undef(Type ty = Type::I64) { return {Kind::Undef, ty, -1, 0, {}}; }
};

struct PhiIncoming {
    BasicBlock* pred = nullptr;
    Value value;
};

class Instruction {
public:
    enum class Kind {
        Alloca,
        Load,
        Store,
        Jmp,
        CondBr,
        Ret,
        Add,
        Sub,
        Mul,
        Div,
        Neg,
        Eq,
        Ne,
        Lt,
        Le,
        SExt8, // Sign-extend low 8 bits (for char promotion in Mem2Reg)
        Call,
        Copy,
        Phi,
    };

    explicit Instruction(Kind kind, BasicBlock* parent = nullptr) : parent_(parent), kind_(kind) {}

    Kind get_kind() const { return kind_; }

    BasicBlock* get_parent() const { return parent_; }
    void set_parent(BasicBlock* parent) { parent_ = parent; }

    bool is_terminator() const {
        return kind_ == Kind::Jmp || kind_ == Kind::CondBr || kind_ == Kind::Ret;
    }
    bool has_result() const { return !dst_.is_none(); }

    // Destination (result) virtual register; Kind::None for instructions with no result.
    const Value& get_dst() const { return dst_; }
    Value& get_dst() { return dst_; }
    void set_dst(Value dst) { dst_ = std::move(dst); }

    // Source value operands (uniformly stored for unary/binary/load/store/call/ret/condbr).
    const std::vector<Value>& get_operands() const { return operands_; }
    std::vector<Value>& get_operands() { return operands_; }
    void add_operand(Value val) { operands_.push_back(std::move(val)); }

    // Load / Store width (I8 or I64).
    Type get_mem_type() const { return mem_type_; }
    void set_mem_type(Type ty) { mem_type_ = ty; }

    // Alloca metadata.
    int get_alloc_size() const { return alloc_size_; }
    void set_alloc_size(int size) { alloc_size_ = size; }
    int get_alloc_align() const { return alloc_align_; }
    void set_alloc_align(int align) { alloc_align_ = align; }

    // Call target function name.
    const std::string& get_callee() const { return callee_; }
    void set_callee(std::string callee) { callee_ = std::move(callee); }

    // Control-flow targets: Jmp uses target_; CondBr uses target_ (true) and false_target_ (false).
    BasicBlock* get_target() const { return target_; }
    void set_target(BasicBlock* bb) { target_ = bb; }
    BasicBlock* get_false_target() const { return false_target_; }
    void set_false_target(BasicBlock* bb) { false_target_ = bb; }

    // Phi incoming [pred -> value] pairs.
    const std::vector<PhiIncoming>& get_phi_incoming() const { return phi_incoming_; }
    std::vector<PhiIncoming>& get_phi_incoming() { return phi_incoming_; }
    void add_phi_incoming(BasicBlock* pred, Value val) {
        phi_incoming_.push_back({pred, std::move(val)});
    }

    // Source line number for .loc debug info.
    int get_line_no() const { return line_no_; }
    void set_line_no(int line_no) { line_no_ = line_no; }

private:
    BasicBlock* parent_ = nullptr;
    Kind kind_;
    Value dst_;
    std::vector<Value> operands_;

    // Flattened instruction-specific payload fields.
    Type mem_type_ = Type::I64;
    int alloc_size_ = 0;
    int alloc_align_ = 8;
    std::string callee_;
    BasicBlock* target_ = nullptr;
    BasicBlock* false_target_ = nullptr;
    std::vector<PhiIncoming> phi_incoming_;
    int line_no_ = 0;
};

class BasicBlock {
public:
    explicit BasicBlock(int id, Function* parent = nullptr, std::string label = {})
        : parent_(parent), id_(id), label_(std::move(label)) {}

    int get_id() const { return id_; }
    void set_id(int id) { id_ = id; }

    const std::string& get_label() const { return label_; }
    void set_label(std::string label) { label_ = std::move(label); }

    Function* get_parent() const { return parent_; }
    void set_parent(Function* parent) { parent_ = parent; }

    const std::vector<std::unique_ptr<Instruction>>& get_instructions() const {
        return instructions_;
    }
    std::vector<std::unique_ptr<Instruction>>& get_instructions() { return instructions_; }

    Instruction* append_inst(std::unique_ptr<Instruction> inst) {
        inst->set_parent(this);
        Instruction* raw = inst.get();
        instructions_.push_back(std::move(inst));
        return raw;
    }

    Instruction* emplace_inst(Instruction::Kind kind) {
        return append_inst(std::make_unique<Instruction>(kind, this));
    }

    Instruction* insert_inst_front(std::unique_ptr<Instruction> inst) {
        inst->set_parent(this);
        Instruction* raw = inst.get();
        instructions_.insert(instructions_.begin(), std::move(inst));
        return raw;
    }

    bool empty() const { return instructions_.empty(); }
    bool has_terminator() const {
        return !instructions_.empty() && instructions_.back()->is_terminator();
    }
    Instruction* get_terminator() const {
        return has_terminator() ? instructions_.back().get() : nullptr;
    }

    const std::vector<BasicBlock*>& get_preds() const { return preds_; }
    std::vector<BasicBlock*>& get_preds() { return preds_; }
    const std::vector<BasicBlock*>& get_successors() const { return successors_; }
    std::vector<BasicBlock*>& get_successors() { return successors_; }

    // Symmetrically add a CFG edge (this -> succ), avoiding duplicate entries.
    void connect_to(BasicBlock* succ) {
        if (!succ)
            return;
        bool found_succ = false;
        for (BasicBlock* s : successors_) {
            if (s == succ) {
                found_succ = true;
                break;
            }
        }
        if (!found_succ)
            successors_.push_back(succ);

        bool found_pred = false;
        for (BasicBlock* p : succ->preds_) {
            if (p == this) {
                found_pred = true;
                break;
            }
        }
        if (!found_pred)
            succ->preds_.push_back(this);
    }

private:
    Function* parent_ = nullptr;
    int id_ = -1;
    std::string label_;
    std::vector<std::unique_ptr<Instruction>> instructions_;
    std::vector<BasicBlock*> preds_;
    std::vector<BasicBlock*> successors_;
};

class Function {
public:
    explicit Function(std::string name, Type ret_type = Type::I64, Module* parent = nullptr)
        : parent_(parent), name_(std::move(name)), ret_type_(ret_type) {}

    Module* get_parent() const { return parent_; }
    void set_parent(Module* parent) { parent_ = parent; }

    const std::string& get_name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }

    Type get_ret_type() const { return ret_type_; }
    void set_ret_type(Type ty) { ret_type_ = ty; }

    const std::vector<Value>& get_params() const { return params_; }
    Value add_param(Type ty = Type::I64) {
        int idx = static_cast<int>(params_.size());
        Value p = Value::param(idx, ty);
        params_.push_back(p);
        return p;
    }

    const std::vector<std::unique_ptr<BasicBlock>>& get_basicblocks() const { return basicblocks_; }
    std::vector<std::unique_ptr<BasicBlock>>& get_basicblocks() { return basicblocks_; }

    BasicBlock* get_entry_block() const {
        return basicblocks_.empty() ? nullptr : basicblocks_.front().get();
    }

    BasicBlock* create_block(std::string label = {}) {
        auto bb = std::make_unique<BasicBlock>(next_block_id_++, this, std::move(label));
        BasicBlock* raw = bb.get();
        basicblocks_.push_back(std::move(bb));
        return raw;
    }

    Value new_vreg(Type ty = Type::I64) { return Value::vreg(next_vreg_id_++, ty); }
    int get_vreg_count() const { return next_vreg_id_; }

private:
    Module* parent_ = nullptr;
    std::string name_;
    Type ret_type_ = Type::I64;
    std::vector<Value> params_;
    std::vector<std::unique_ptr<BasicBlock>> basicblocks_;
    int next_vreg_id_ = 0;
    int next_block_id_ = 0;
};

class Global {
public:
    enum class InitKind {
        Zero,  // Uninitialized (.zero size)
        Int,   // Scalar integer initializer (.quad init_int)
        Bytes, // Raw bytes / string literal (.byte ...)
    };

    Global(std::string name, int size, Module* parent = nullptr)
        : parent_(parent), name_(std::move(name)), size_(size) {}

    Module* get_parent() const { return parent_; }
    void set_parent(Module* parent) { parent_ = parent; }

    const std::string& get_name() const { return name_; }
    int get_size() const { return size_; }

    InitKind get_init_kind() const { return init_kind_; }

    int64_t get_init_int() const { return init_int_; }
    void set_init_int(int64_t val) {
        init_int_ = val;
        init_kind_ = InitKind::Int;
    }

    const std::string& get_init_bytes() const { return init_bytes_; }
    void set_init_bytes(std::string bytes) {
        init_bytes_ = std::move(bytes);
        init_kind_ = InitKind::Bytes;
    }

private:
    Module* parent_ = nullptr;
    std::string name_;
    int size_ = 0;
    InitKind init_kind_ = InitKind::Zero;
    int64_t init_int_ = 0;
    std::string init_bytes_;
};

class Module {
public:
    explicit Module(std::string filename = {}) : filename_(std::move(filename)) {}

    const std::string& get_filename() const { return filename_; }
    void set_filename(std::string filename) { filename_ = std::move(filename); }

    const std::vector<std::unique_ptr<Global>>& get_globals() const { return globals_; }
    std::vector<std::unique_ptr<Global>>& get_globals() { return globals_; }

    const std::vector<std::unique_ptr<Function>>& get_functions() const { return functions_; }
    std::vector<std::unique_ptr<Function>>& get_functions() { return functions_; }

    Global* create_global(std::string name, int size) {
        auto g = std::make_unique<Global>(std::move(name), size, this);
        Global* raw = g.get();
        globals_.push_back(std::move(g));
        return raw;
    }

    Function* create_function(std::string name, Type ret_type = Type::I64) {
        auto fn = std::make_unique<Function>(std::move(name), ret_type, this);
        Function* raw = fn.get();
        functions_.push_back(std::move(fn));
        return raw;
    }

private:
    std::string filename_;
    std::vector<std::unique_ptr<Global>> globals_;
    std::vector<std::unique_ptr<Function>> functions_;
};

void dump_ir(const Function& fn, std::ostream& out);
void dump_ir(const Module& mod, std::ostream& out);

} // namespace ir