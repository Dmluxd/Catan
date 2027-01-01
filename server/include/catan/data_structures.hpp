#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <limits>

namespace catan::ds {

// Owns a contiguous buffer and grows geometrically. Amortized O(1) append.
template<class T>
class DynamicArray {
    T* data_{nullptr};
    std::size_t size_{0}, capacity_{0};
    void grow() {
        const std::size_t next = capacity_ == 0 ? 4 : capacity_ * 2;
        T* fresh = new T[next];
        for (std::size_t i=0;i<size_;++i) fresh[i] = std::move(data_[i]);
        delete[] data_; data_=fresh; capacity_=next;
    }
public:
    DynamicArray() = default;
    DynamicArray(const DynamicArray& other) { reserve(other.capacity_); for(std::size_t i=0;i<other.size_;++i) pushBack(other[i]); }
    DynamicArray& operator=(const DynamicArray& other) { if(this!=&other){ DynamicArray copy(other); swap(copy); } return *this; }
    DynamicArray(DynamicArray&& o) noexcept : data_(o.data_),size_(o.size_),capacity_(o.capacity_) { o.data_=nullptr;o.size_=o.capacity_=0; }
    DynamicArray& operator=(DynamicArray&& o) noexcept { if(this!=&o){delete[] data_;data_=o.data_;size_=o.size_;capacity_=o.capacity_;o.data_=nullptr;o.size_=o.capacity_=0;}return *this; }
    ~DynamicArray(){delete[] data_;}
    void swap(DynamicArray& o) noexcept { std::swap(data_,o.data_);std::swap(size_,o.size_);std::swap(capacity_,o.capacity_); }
    void reserve(std::size_t n){if(n<=capacity_)return;T* p=new T[n];for(std::size_t i=0;i<size_;++i)p[i]=std::move(data_[i]);delete[] data_;data_=p;capacity_=n;}
    void pushBack(const T& v){if(size_==capacity_)grow();data_[size_++]=v;}
    void pushBack(T&& v){if(size_==capacity_)grow();data_[size_++]=std::move(v);}
    void popBack(){if(empty())throw std::out_of_range("DynamicArray::popBack");--size_;}
    T& operator[](std::size_t i){if(i>=size_)throw std::out_of_range("DynamicArray index");return data_[i];}
    const T& operator[](std::size_t i)const{if(i>=size_)throw std::out_of_range("DynamicArray index");return data_[i];}
    T& at(std::size_t i){return (*this)[i];} const T& at(std::size_t i)const{return (*this)[i];}
    std::size_t size()const noexcept{return size_;} std::size_t capacity()const noexcept{return capacity_;}
    bool empty()const noexcept{return size_==0;} void clear()noexcept{size_=0;}
};

// Singly linked list used for hash-table separate chaining and general sequences.
template<class T>
class SinglyLinkedList {
    struct Node{T value;Node* next;Node(const T& v,Node* n):value(v),next(n){}};
    Node* head_{nullptr}; Node* tail_{nullptr}; std::size_t size_{0};
public:
    SinglyLinkedList()=default; SinglyLinkedList(const SinglyLinkedList&)=delete; SinglyLinkedList& operator=(const SinglyLinkedList&)=delete;
    ~SinglyLinkedList(){clear();}
    void pushFront(const T& v){head_=new Node(v,head_);if(!tail_)tail_=head_;++size_;}
    void pushBack(const T& v){Node*n=new Node(v,nullptr);if(tail_)tail_->next=n;else head_=n;tail_=n;++size_;}
    bool removeFirst(const T& v){Node* p=nullptr;Node* c=head_;while(c){if(c->value==v){if(p)p->next=c->next;else head_=c->next;if(tail_==c)tail_=p;delete c;--size_;return true;}p=c;c=c->next;}return false;}
    T* find(const T& v){for(Node*n=head_;n;n=n->next)if(n->value==v)return &n->value;return nullptr;}
    const T* find(const T& v)const{for(Node*n=head_;n;n=n->next)if(n->value==v)return &n->value;return nullptr;}
    template<class Predicate> T* findIf(Predicate pred){for(Node*n=head_;n;n=n->next)if(pred(n->value))return &n->value;return nullptr;}
    template<class Predicate> bool removeIf(Predicate pred){Node*p=nullptr;Node*c=head_;while(c){if(pred(c->value)){if(p)p->next=c->next;else head_=c->next;if(tail_==c)tail_=p;delete c;--size_;return true;}p=c;c=c->next;}return false;}
    template<class F> void forEach(F f)const{for(Node*n=head_;n;n=n->next)f(n->value);}
    void clear()noexcept{while(head_){Node*n=head_;head_=head_->next;delete n;}tail_=nullptr;size_=0;}
    std::size_t size()const noexcept{return size_;} bool empty()const noexcept{return size_==0;}
};

template<class T>
class Stack {
    DynamicArray<T> items_;
public:
    void push(const T& v){items_.pushBack(v);} void push(T&& v){items_.pushBack(std::move(v));}
    T pop(){if(empty())throw std::out_of_range("Stack::pop");T v=std::move(items_[items_.size()-1]);items_.popBack();return v;}
    T& peek(){if(empty())throw std::out_of_range("Stack::peek");return items_[items_.size()-1];}
    const T& peek()const{if(empty())throw std::out_of_range("Stack::peek");return items_[items_.size()-1];}
    bool isEmpty()const noexcept{return items_.empty();} bool empty()const noexcept{return items_.empty();}
    std::size_t size()const noexcept{return items_.size();}
};

template<class T>
class CircularQueue {
    T* data_{nullptr}; std::size_t cap_{0},head_{0},tail_{0},size_{0};
    void grow(){const std::size_t nc=cap_?cap_*2:8;T*p=new T[nc];for(std::size_t i=0;i<size_;++i)p[i]=std::move(data_[(head_+i)%cap_]);delete[]data_;data_=p;cap_=nc;head_=0;tail_=size_;}
public:
    CircularQueue()=default;CircularQueue(const CircularQueue&)=delete;CircularQueue&operator=(const CircularQueue&)=delete;~CircularQueue(){delete[]data_;}
    void enqueue(const T&v){if(size_==cap_)grow();data_[tail_]=v;tail_=(tail_+1)%cap_;++size_;}
    void enqueue(T&&v){if(size_==cap_)grow();data_[tail_]=std::move(v);tail_=(tail_+1)%cap_;++size_;}
    T dequeue(){if(empty())throw std::out_of_range("CircularQueue::dequeue");T v=std::move(data_[head_]);head_=(head_+1)%cap_;--size_;return v;}
    T& peek(){if(empty())throw std::out_of_range("CircularQueue::peek");return data_[head_];}
    const T& peek()const{if(empty())throw std::out_of_range("CircularQueue::peek");return data_[head_];}
    bool isEmpty()const noexcept{return size_==0;}bool empty()const noexcept{return size_==0;}std::size_t size()const noexcept{return size_;}
};

template<class K,class V,class Hash=std::hash<K>,class Equal=std::equal_to<K>>
class HashMap {
    struct Entry{K key;V value;Entry(const K&k,const V&v):key(k),value(v){}};
    SinglyLinkedList<Entry>** buckets_{nullptr};std::size_t capacity_{16},size_{0};Hash hash_{};Equal equal_{};
    void allocate(std::size_t n){buckets_=new SinglyLinkedList<Entry>*[n]{};capacity_=n;}
    void rehash(std::size_t n){auto** old=buckets_;auto oldCap=capacity_;allocate(n);size_=0;for(std::size_t i=0;i<oldCap;++i){if(old[i]){old[i]->forEach([this](const Entry&e){put(e.key,e.value);});delete old[i];}}delete[]old;}
public:
    HashMap(){allocate(capacity_);}HashMap(const HashMap&)=delete;HashMap&operator=(const HashMap&)=delete;~HashMap(){for(std::size_t i=0;i<capacity_;++i)delete buckets_[i];delete[]buckets_;}
    bool put(const K&k,const V&v){auto idx=hash_(k)%capacity_;if(!buckets_[idx])buckets_[idx]=new SinglyLinkedList<Entry>();auto* e=buckets_[idx]->findIf([&](const Entry& item){return equal_(item.key,k);});if(e){e->value=v;return false;}buckets_[idx]->pushFront(Entry{k,v});++size_;if(static_cast<double>(size_)/capacity_>0.75)rehash(capacity_*2);return true;}
    V* get(const K&k){auto idx=hash_(k)%capacity_;if(!buckets_[idx])return nullptr;auto*e=buckets_[idx]->findIf([&](const Entry& item){return equal_(item.key,k);});return e?&e->value:nullptr;}
    const V* get(const K&k)const{auto idx=hash_(k)%capacity_;if(!buckets_[idx])return nullptr;auto*e=buckets_[idx]->findIf([&](const Entry& item){return equal_(item.key,k);});return e?&e->value:nullptr;}
    bool contains(const K&k)const{return get(k)!=nullptr;}
    bool remove(const K&k){auto idx=hash_(k)%capacity_;if(!buckets_[idx])return false;const bool ok=buckets_[idx]->removeIf([&](const Entry& item){return equal_(item.key,k);});if(ok)--size_;return ok;}
    std::size_t size()const noexcept{return size_;}std::size_t bucketCount()const noexcept{return capacity_;}
};

template<class T,class Compare=std::less<T>>
class MinHeap {
    DynamicArray<T> a_;Compare less_{};
    void up(std::size_t i){while(i){auto p=(i-1)/2;if(!less_(a_[i],a_[p]))break;std::swap(a_[i],a_[p]);i=p;}}
    void down(std::size_t i){for(;;){auto l=i*2+1,r=l+1,m=i;if(l<a_.size()&&less_(a_[l],a_[m]))m=l;if(r<a_.size()&&less_(a_[r],a_[m]))m=r;if(m==i)break;std::swap(a_[i],a_[m]);i=m;}}
public:
    void insert(const T&v){a_.pushBack(v);up(a_.size()-1);}void insert(T&&v){a_.pushBack(std::move(v));up(a_.size()-1);}
    T extractMin(){if(empty())throw std::out_of_range("MinHeap::extractMin");T v=std::move(a_[0]);if(a_.size()==1){a_.popBack();return v;}a_[0]=std::move(a_[a_.size()-1]);a_.popBack();down(0);return v;}
    const T& peek()const{if(empty())throw std::out_of_range("MinHeap::peek");return a_[0];}
    bool isEmpty()const noexcept{return a_.empty();}bool empty()const noexcept{return a_.empty();}std::size_t size()const noexcept{return a_.size();}
};

template<class T,class Compare=std::less<T>>
class AVLTree {
    struct Node{T value;Node*left{nullptr};Node*right{nullptr};int height{1};explicit Node(const T&v):value(v){}};
    Node*root_{nullptr};std::size_t size_{0};Compare less_{};
    static int h(Node*n){return n?n->height:0;}static void fix(Node*n){n->height=1+(h(n->left)>h(n->right)?h(n->left):h(n->right));}
    static Node*rotR(Node*y){Node*x=y->left;Node*t=x->right;x->right=y;y->left=t;fix(y);fix(x);return x;}
    static Node*rotL(Node*x){Node*y=x->right;Node*t=y->left;y->left=x;x->right=t;fix(x);fix(y);return y;}
    Node*balance(Node*n){if(!n)return n;fix(n);int b=h(n->left)-h(n->right);if(b>1){if(h(n->left->right)>h(n->left->left))n->left=rotL(n->left);return rotR(n);}if(b< -1){if(h(n->right->left)>h(n->right->right))n->right=rotR(n->right);return rotL(n);}return n;}
    Node*insertNode(Node*n,const T&v,bool&added){if(!n){added=true;return new Node(v);}if(less_(v,n->value))n->left=insertNode(n->left,v,added);else if(less_(n->value,v))n->right=insertNode(n->right,v,added);else return n;return balance(n);}
    Node*eraseNode(Node*n,const T&v,bool&removed){if(!n)return nullptr;if(less_(v,n->value))n->left=eraseNode(n->left,v,removed);else if(less_(n->value,v))n->right=eraseNode(n->right,v,removed);else{removed=true;if(!n->left||!n->right){Node*t=n->left?n->left:n->right;delete n;return t;}Node*s=n->right;while(s->left)s=s->left;n->value=s->value;bool dummy=false;n->right=eraseNode(n->right,s->value,dummy);}return balance(n);}
    static void destroy(Node*n){if(n){destroy(n->left);destroy(n->right);delete n;}}
    template<class F>static void walk(Node*n,F&f){if(n){walk(n->left,f);f(n->value);walk(n->right,f);}}
public:
    AVLTree()=default;AVLTree(const AVLTree&)=delete;AVLTree&operator=(const AVLTree&)=delete;~AVLTree(){destroy(root_);}
    bool insert(const T&v){bool a=false;root_=insertNode(root_,v,a);if(a)++size_;return a;}
    bool remove(const T&v){bool r=false;root_=eraseNode(root_,v,r);if(r)--size_;return r;}
    const T*find(const T&v)const{Node*n=root_;while(n){if(less_(v,n->value))n=n->left;else if(less_(n->value,v))n=n->right;else return &n->value;}return nullptr;}
    template<class F>void inOrder(F f)const{walk(root_,f);}std::size_t size()const noexcept{return size_;}bool empty()const noexcept{return size_==0;}
};

template<class T,class Compare=std::less<T>>
void mergeSort(T* data,std::size_t n,Compare cmp={}) {
    if(n<2)return;T*tmp=new T[n];
    auto sort=[&](auto&&self,std::size_t lo,std::size_t hi)->void{if(hi-lo<2)return;auto mid=lo+(hi-lo)/2;self(self,lo,mid);self(self,mid,hi);std::size_t i=lo,j=mid,k=lo;while(i<mid&&j<hi)tmp[k++]=cmp(data[j],data[i])?data[j++]:data[i++];while(i<mid)tmp[k++]=data[i++];while(j<hi)tmp[k++]=data[j++];for(k=lo;k<hi;++k)data[k]=std::move(tmp[k]);};
    sort(sort,0,n);delete[]tmp;
}

template<class T,class Compare=std::less<T>>
std::size_t lowerBound(const T*data,std::size_t n,const T&value,Compare cmp={}){std::size_t lo=0,hi=n;while(lo<hi){auto mid=lo+(hi-lo)/2;if(cmp(data[mid],value))lo=mid+1;else hi=mid;}return lo;}

} // namespace catan::ds
