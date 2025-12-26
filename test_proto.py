import pytest
from proto import OrderBook, Order

class TestProto:
    
    @pytest.fixture
    def proto_instance(self):
        return OrderBook()
    
    def test_process_buy_order_no_match(self, proto_instance):
        order = Order(order_id=1, side='buy', price=100, quantity=10)
        proto_instance.process_order(order)
        assert len(proto_instance.bids) == 1
        assert proto_instance.bids[0].order_id == 1
        assert len(proto_instance.asks) == 0

    def test_process_sell_order_no_match(self, proto_instance):
        order = Order(order_id=2, side='sell', price=105, quantity=5)
        proto_instance.process_order(order)
        assert len(proto_instance.asks) == 1
        assert proto_instance.asks[0].order_id == 2
        assert len(proto_instance.bids) == 0

    def test_process_buy_order_with_match(self, proto_instance):
        sell_order = Order(order_id=3, side='sell', price=100, quantity=10)
        proto_instance.process_order(sell_order)

        buy_order = Order(order_id=4, side='buy', price=105, quantity=5)
        proto_instance.process_order(buy_order)

        assert len(proto_instance.bids) == 0
        assert len(proto_instance.asks) == 1