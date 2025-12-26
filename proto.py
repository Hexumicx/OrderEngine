import heapq

class Order:
    def __init__(self, order_id, side, price, quantity):
        self.order_id = order_id
        self.side = side  
        self.price = price
        self.quantity = quantity

    def __lt__(self, other: "Order"):
        if self.side == 'buy':
            return self.price > other.price  
        else:
            return self.price < other.price

class OrderBook:
    def __init__(self):
        self.bids: list[Order] = []  
        self.asks: list[Order] = []  

    def process_order(self, incoming_order):
        if incoming_order.side == 'buy':
            self.match_buy(incoming_order)
        else:
            self.match_sell(incoming_order)

    def match_buy(self, order: Order):
        while self.asks and order.price >= self.asks[0].price:
            best_ask = self.asks[0]
            trade_qty = min(order.quantity, best_ask.quantity)
            
            print(f"Trade executed: Buy {trade_qty} @ {best_ask.price}")

            order.quantity -= trade_qty
            best_ask.quantity -= trade_qty

            if best_ask.quantity == 0:
                heapq.heappop(self.asks)

            if order.quantity == 0:
                return
            
        heapq.heappush(self.bids, order)

    def match_sell(self, order: Order):
        while self.bids and order.price <= -self.bids[0].price:
            best_bid = self.bids[0]
            trade_qty = min(order.quantity, best_bid.quantity)
            
            print(f"Trade executed: Sell {trade_qty} @ {-best_bid.price}")

            order.quantity -= trade_qty
            best_bid.quantity -= trade_qty

            if best_bid.quantity == 0:
                heapq.heappop(self.bids)

            if order.quantity == 0:
                return
            
        heapq.heappush(self.asks, order)